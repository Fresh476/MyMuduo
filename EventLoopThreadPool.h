#pragma once

#include <functional>
#include <string>
#include <vector>
#include <memory>
#include "noncopyable.h"

using std::function;
using std::string;
using std::vector;
using std::unique_ptr;
using std::shared_ptr;

class EventLoop;
class EventLoopThread;

/*
    EventLoopThreadPool类:完成事件循环线程池管理工作,将mainLoop/subLoop集合/EventLoopThread集合统一起来
    核心作用:线程管理/负载均衡/支持单Reactor模式

    EventLoopThreadPool类的主要成员为:
    1.baseLoop_:主事件循环对象的地址,负责给从事件循环分配Channel
    2.threads_:所有的EventLoopThread线程,每个EventLoopThread持有一个EventLoop,执行一个loop()方法
    3.loops_:所有要使用到的EventLoop对象,即执行loop()方法的对象
        注意EventLoopThreadPool是threads_的持有者,但不持有loops_,loops_成员是为了高效率地访问每个EventLoop
    4.name_:线程池名称
    5.numThreads_:线程池中线程的数量,若为0则进入单Reactor模式
    6.next_:下一个可用的从loop对象在loops_集合中的下标
    7.标志位started_:是否已开启线程池

    EventLoopThreadPool类的主要方法为:
    1.构造函数:根据传入的baseLoop地址和线程池名称构造EventLoopThreadPool对象
    2.setThreadNum():设置线程池中线程的数量,即subLoop的数量
    3.start():启动线程池,创建指定数量的事件循环线程,将每个thread和loop的信息保存起来
    4.getNextLoop():多线程模式下以轮询的方式选出一个可用的subLoop,返回该EventLoop的地址
    5.getAllLoops():get方法,若为单Reactor模式则返回baseLoop,否则返回loops_
    6.started()/name():get方法,返回started_/name_
*/
class EventLoopThreadPool:noncopyable{
public:
    using ThreadInitCallback=function<void(EventLoop*)>;
    EventLoopThreadPool(EventLoop* baseloop,const string& nameArg);
    ~EventLoopThreadPool();

    void setThreadNum(int numThreads){numThreads_=numThreads;} 
    void start(const ThreadInitCallback &cb = ThreadInitCallback()); // 核心API
    EventLoop* getNextLoop(); 
    vector<EventLoop*> getAllLoops(); 

    bool started()const{return started_;}
    const string name()const {return name_;}
private:
private:
    EventLoop *baseLoop_; // 主事件循环(核心成员)
    string name_; // 线程池名称
    bool started_; // 是否已开启线程池
    int numThreads_; // 线程池中线程的数量
    int next_; // 下一个可用的subLoop的下标
    vector<unique_ptr<EventLoopThread> >threads_; // 事件循环线程池(核心成员)
    vector<EventLoop*>loops_; // 所有的从事件循环(核心成员)
};