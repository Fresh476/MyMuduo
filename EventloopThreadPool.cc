#include "EventLoopThreadPool.h"
#include "EventLoopThread.h"

/*
    构造函数:接收外部传入的baseLoop地址和线程池名称
    将baseLoop赋值给baseLoop_成员,started_标志位默认为false,初始线程数为0
*/
EventLoopThreadPool::EventLoopThreadPool(
    EventLoop *baseloop,const string& nameArg):
    baseLoop_(baseloop),name_(nameArg),
    started_(false),numThreads_(0),next_(0){
}

/*
    析构函数:EventLoopThreadPool使用智能指针unique_ptr管理所有的thread,无需手动释放
    loops_成员不被EventLoopThreadPool所持有,不需要在析构函数中释放
*/
EventLoopThreadPool::~EventLoopThreadPool(){
}

/*
    start():核心API,启动线程池,创建指定数量的EventLoopThread对象作为subReactor并保存
    然后调用它们的startLoop()方法启动其线程函数,同时获取subLoop的地址并保存
    如果是单Reactor模式,则在baseLoop_中执行线程初始化回调
*/
void EventLoopThreadPool::start(const ThreadInitCallback &cb){
    started_=true;
    for(int i=0;i<numThreads_;++i){
        const int len=name_.size()+32;
        char buf[len]={0};
        snprintf(buf,sizeof(buf),"%s %d",name_.c_str(),i);
        EventLoopThread *t=new EventLoopThread(cb,buf); 
        threads_.push_back(unique_ptr<EventLoopThread>(t)); 
        loops_.push_back(t->startLoop()); 
    }
    if(numThreads_==0&&cb){
        cb(baseLoop_);
    }
}

/*
    getNextLoop():如果是单Reactor模式,直接返回baseLoop_
    否则采用轮询算法从loops_集合中获取下一个可用的subLoop并返回,并使next_下移一位
*/
EventLoop* EventLoopThreadPool::getNextLoop(){
    EventLoop* loop=baseLoop_; 
    if(!loops_.empty()){
        loop=loops_[next_];
        next_++;
        if(next_>=loops_.size()){
            next_=0;
        }
    }
    return loop;
}

/*
    getAllLoops():如果是单Reactor模式,则返回baseLoop_
    否则返回loops_,即subLoop的集合
*/
vector<EventLoop*> EventLoopThreadPool::getAllLoops(){
    if(loops_.empty()){
        return vector<EventLoop*>(1,baseLoop_);
    }
    else{
        return loops_;
    }
}
