#pragma once

#include <functional>
#include <vector>
#include <atomic>
#include <memory>
#include <mutex>
#include "noncopyable.h"
#include "Timestamp.h"
#include "CurrentThread.h"

using std::function;
using std::vector;
using std::atomic_bool;
using std::unique_ptr;
using std::shared_ptr;
using std::mutex;

class Channel;
class Poller;

/*
    EventLoop事件循环类:遵守one loop per thread原则(每个EventLoop绑定一个线程,充分利用多核CPU)
    主要功能:协同Channel和EPollPoller工作,实现持续监听、反复处理，即循环地调用poll()
    EventLoop封装整合了Channel和EPollPoller,向上提供了更方便的接口

    EventLoop的特殊机制:
    1.保证每个线程有且只有一个专属的EventLoop对象,大多数操作禁止跨线程执行,避免加锁开销
    只有quit()/wakeup()支持跨线程操作,其余的跨线程任务只能通过queueInLoop()方法执行
    除了wakeupFd以外,唯一可以跨线程访问的是任务队列pendingFunctors_,专门用于接收各个线程投递来的任务
    只有它需要被互斥锁保护
    2.跨线程唤醒机制:当subLoop阻塞在poll()处时,如果mainLoop接收了一个新的Channel,用轮询算法确定一个subLoop,
    然后向该subLoop的wakeupFd_写入数据,触发其wakeupChannel的可读事件回调,解除其在poll()处的阻塞
    此外也可以用于各个loop之间的相互唤醒(投递任务)以及subLoop对mainLoop的唤醒

    EventLoop类的主要成员为:
    1.poller_:当前EventLoop对象持有的唯一的Poller(父类智能指针),用于管理Channel和执行poll()
    2.activeChannels_:每次poller_调用poll()返回的活跃的Channel列表,在loop()中进行处理
    3.pendingFunctors_:存储该EventLoop所有待执行的任务(回调)
    4.mutex_:保护pendingFunctors_的互斥锁
    5.wakeupFd_:用于跨线程唤醒的fd,解除poller_成员在poll()中的阻塞状态
    6.wakeupChannel_:封装wakeupFd_及其感兴趣的事件类型和回调函数,当触发wakeupFd_时自动执行handleRead()
    7.threadId_:保存创建当前EventLoop对象的线程ID,用于检查one loop per thread
    8.quit_/looping_:状态标志,表示当前EventLoop是否退出/是否在循环中

    EventLoop类的主要方法为:
    1.构造函数:创建poller_,创建wakeupFd_和wakeupChannel并设置回调,设置其余标志位并记录当前线程ID
    2.析构函数:取消使能wakeupChannel_,关闭wakeupFd_
    3.loop():核心API,循环驱动底层的poller_调用poll()方法获取活跃的Channel列表,逐个处理活跃的Channel;
        最后执行任务队列中的任务,然后继续下一轮循环
    4.quit():停止循环,支持跨线程调度(需唤醒)
    5.updateChannel()/removeChannel():管理Channel,驱动底层的poller_执行对应操作
    6.bool hasChannel():检验传入的Channel是否已加入poller_中
    7.bool isInLoopThread():检验当前线程是否为创建当前EventLoop对象的线程
    8.runInLoop()/queueInLoop():支持跨线程任务调度,其中runInLoop()封装了queueInLoop()
        把指定的任务加入当前线程/其它线程的EventLoop中执行
    9.wakeup():向自己的wakeupFd_成员写入一个数据,触发wakeupFd_的写事件,激活wakeupChannel
    10.handleRead():是wakeupChannel注册的回调函数,读取写入的数据,解除poll()处的阻塞状态
    11.doPendingFunctors():执行任务队列中的所有任务
*/
class EventLoop: noncopyable{
public:
    using Functor=function<void()>;
    EventLoop();
    ~EventLoop();

    void loop(); 
    void quit();

    Timestamp pollReturnTime()const {return pollReturnTime_;}

    // 跨线程的任务调度
    void runInLoop(Functor cb);  // 核心API
    void queueInLoop(Functor cb); 
    void wakeup(); // 核心API
    
    // Channel管理
    void updateChannel(Channel* channel); 
    void removeChannel(Channel* channel);
    bool hasChannel(Channel* channel);

    // 判断EventLoop对象是否在自己的线程里面
    bool isInLoopThread()const{return threadId_==CurrentThread::tid();}
private:
    void handleRead(); // wakeupChannel的可读回调
    void doPendingFunctors(); // 执行任务队列中的任务
private:
    using ChannelList=vector<Channel*>;
    atomic_bool looping_;
    atomic_bool quit_; 

    const pid_t threadId_; // 记录创建EventLoop的线程的ID 

    atomic_bool callingPendingFunctors_; // 当前loop是否有需要执行的回调操作
    vector<Functor> pendingFunctors_; // 存储所有需要执行的任务
    mutex mutex_; // 保护pendingFunctors_的线程安全
    
    unique_ptr<Poller> poller_; // 所管理的Poller(核心成员)
    Timestamp pollReturnTime_; // Poller返回发生事件的channels的时间点

    int wakeupFd_; // (核心成员)
    unique_ptr<Channel> wakeupChannel_; // 封装wakeUpFd_及其感兴趣的事件回调(核心成员)

    ChannelList activeChannels_; // poller_调用poll()获取的所有的活跃的Channel(核心成员)
};