#include <sys/eventfd.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include "Logger.h"
#include "EventLoop.h"
#include "Poller.h"
#include "Channel.h"

using std::bind;
using std::unique_lock;

/*
    防止一个线程创建多个EventLoop,如果该指针不为空,则不能创建新的EventLoop
    每个线程都有一个自己的t_loopInThisThread,故使用__thread关键字
    Poller的IO复用接口超时时间设置为10s,若设置为-1则一直阻塞
*/
__thread EventLoop *t_loopInThisThread=nullptr;
const int kPollTimeMs=-1;

/*
    createEventFd():创建用于唤醒EventLoop的eventfd,并将eventfd设置为非阻塞状态
    eventfd的使用方法:当需要唤醒时调用write()向eventfd写入8字节的数据,触发可读事件
    然后在对应的事件回调中调用read()读取8字节的数据,自动解除poll()处的阻塞
    eventfd写入什么不重要,重要的是有写入的动作,以此来唤醒subReactor
*/
int createEventFd(){
    int evtfd=::eventfd(0,EFD_CLOEXEC|EFD_NONBLOCK);
    if(evtfd<0){
        LOG_FATAL("eventfd error: %d\n",errno);
    }
    return evtfd;
}

/*
    构造函数:记录当前线程的ID,获取Poller实例,创建wakeupFd_,构造wakeupChannel
    然后给wakeupChannel_注册可读事件回调,即EventLoop::handleRead(),并监听可读事件
    为了保证one loop per thread,需要记录当前EventLoop对象的地址,若不为空则不能再次创建
*/
EventLoop::EventLoop():
    looping_(false),quit_(false),
    callingPendingFunctors_(false),
    threadId_(CurrentThread::tid()),
    poller_(Poller::newDefaultPoller(this)),
    wakeupFd_(createEventFd()),wakeupChannel_(new Channel(this,wakeupFd_)){
    LOG_DEBUG("EventLoop create %p in thread %d \n",this,threadId_);
    if(t_loopInThisThread){
        LOG_FATAL("Another EventLoop %p exists in this thread %d \n",
            t_loopInThisThread,threadId_);
    }
    else{
        t_loopInThisThread=this;
    }
    wakeupChannel_->setReadCallBack(bind(&EventLoop::handleRead,this));
    wakeupChannel_->enableReading();
}

/*
    析构函数:解除wakeupChannel使能并从poller_中移除,然后关闭wakeupFd_
*/
EventLoop::~EventLoop(){
    wakeupChannel_->disableAll(); 
    wakeupChannel_->remove(); 
    ::close(wakeupFd_); 
    t_loopInThisThread=nullptr;
}

/*
    updateChannel()/removeChannel():通过底层的poller_管理传入的Channel
    调用poller_的成员对传入的Channel进行更新/移除
    bool hasChannel():令底层的poller_检查传入的Channel是否已加入poller_中
    函数调用链:Channel => EventLoop => Poller
*/
void EventLoop::updateChannel(Channel* channel){
    poller_->updateChannel(channel);
}

void EventLoop::removeChannel(Channel* channel){
    poller_->removeChannel(channel);
}

bool EventLoop::hasChannel(Channel* channel){
    return poller_->hasChannel(channel);
}

/*
    loop():核心API,开启事件循环,令底层的poller_循环调用poll()获取活跃的Channel列表
    然后遍历该列表,对每个Channel调用其handleEvent()进行处理
    注意loop()监听两类fd,一类是客户端的fd,一类是自己的wakeupFd_
    假如当前subLoop阻塞在poll()处,需要通过mainLoop向自己写入wakeupFd_进行唤醒,
    然后才能执行doPendingFunctors(),即任务队列中的任务
*/
void EventLoop::loop(){
    looping_=true;
    quit_=false;
    //LOG_INFO("EventLoop %p start looping \n",this);
    while(!quit_){
        activeChannels_.clear();
        pollReturnTime_=poller_->poll(kPollTimeMs,&activeChannels_); // 阻塞警告
        for(Channel* channel:activeChannels_){
            channel->handleEvent(pollReturnTime_);
        }
        doPendingFunctors();
    }
    //LOG_INFO("EventLoop %p stop looping.\n",this);
    looping_=false;
}

/*
    quit():退出事件循环,支持跨线程调用
    将quit_标志位置为true,此后不再满足loop()中的循环条件
    但如果是跨线程调用,此时对方可能阻塞在poll()处,导致无法开启下一轮循环,因此需要唤醒
*/
void EventLoop::quit(){
    quit_=true;
    if(!isInLoopThread()){
        wakeup();
    }
}

/*
    wakeup():唤醒loop()所在线程,解除poll()处的阻塞
    通过调用write()向wakeupFd_写入一个8字节数据激活wakeupChannel_的可读事件
    然后执行其回调函数EventLoop::handleRead()
*/
void EventLoop::wakeup(){
    uint64_t one=1;
    ssize_t n=write(wakeupFd_,&one,sizeof(one));
    if(n!=sizeof(one)){
        LOG_ERROR("EventLoop::wakeup() writes %ld bytes instead of 8. \n",n);
    }
}

/*
    handleRead():私有辅助函数,wakeupChannel_的回调函数
    调用read()读取wakeupFd_的数据,解除poll()处的阻塞
*/
void EventLoop::handleRead(){
    uint64_t one=1;
    ssize_t n=read(wakeupFd_,&one,sizeof(one));
    if(n!=sizeof(one)){
        LOG_ERROR("EventLoop::handleRead() reads %ld bytes instead of 8.\n",n);
    }
}

/*
    runInLoop()/queueInLoop():任务投递方法
    runInLoop()是通用接口,对于传入的任务,如果当前线程是loop所在的线程,则直接执行
    如果不是loop所在的线程,则调用queueInLoop(),跨线程投递任务
    queueInLoop()专门处理跨线程任务投递,将任务队列上锁后把任务加入到队列中
    然后loop线程可能正在执行回调,导致执行完毕后又阻塞在poll()处,因此需要wakeup()唤醒
*/
void EventLoop::runInLoop(Functor cb){
    if(isInLoopThread()){
        cb();
    }
    else{
        queueInLoop(cb);
    }
}

void EventLoop::queueInLoop(Functor cb){
    {
        unique_lock<mutex>lock(mutex_); 
        pendingFunctors_.emplace_back(cb);
    }
    if(!isInLoopThread()||callingPendingFunctors_){
        wakeup(); 
    }
}

/*
    doPendingFunctors():执行任务队列中的任务
    由于任务队列需要跨线程访问,执行期间需要一直加锁,效率很低
    故创建一个临时任务队列,将pendingFunctors_的内容与其交换,仅交换过程需要加锁
    然后依次执行该临时任务队列中的任务,成员pendingFunctors_空闲出来,可以被其它线程访问
*/
void EventLoop::doPendingFunctors(){
    vector<Functor>functors;
    callingPendingFunctors_=true; 
    {
        unique_lock<mutex>lock(mutex_);
        functors.swap(pendingFunctors_);
    }
    for(const Functor &functor:functors){
        functor(); 
    }
    callingPendingFunctors_=false; 
}

