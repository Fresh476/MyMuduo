#pragma once

#include <functional>
#include <mutex>
#include <string>
#include <condition_variable>
#include "Thread.h"
#include "noncopyable.h"

using std::function;
using std::bind;
using std::mutex;
using std::condition_variable;
using std::string;
using std::unique_lock;

class EventLoop;

/*
    EventLoopThread类:实现线程thread与事件循环EventLoop的一对一绑定
    同时实现自动资源管理和线程同步,采用工厂模式创建并获取EventLoop,并自动开启循环

    EventLoopThread类的主要成员为:
    1.loop_:所管理的EventLoop对象地址
    2.thread_:执行loop()方法的线程ID
    3.mutex_/cond_:互斥锁与条件变量,在获取/绑定/释放底层的事件循环对象时使用
    4.标志位exiting_:标志事件循环是否已退出
    5.callback_:线程初始化回调函数,由用户自定义,默认为空,执行时机为EventLoop对象创建后,loop()方法调用前

    EventLoopThread类的主要方法为:
    1.构造函数:通过传入的线程初始化回调对象和线程名构造EventLoopThread对象
    2.析构函数:将标志位置为true,先后让loop_和thread_停止工作
    3.threadFunc():thread_成员绑定的线程函数,创建EventLoop对象绑定到成员loop_,最后执行其loop()方法
    4.startLoop():核心API,先启动thread_令其执行threadFunc,等待loop_成员被绑定后将其返回
*/
class EventLoopThread: noncopyable{
public:
    using ThreadInitCallback=function<void(EventLoop*)>; // 线程初始化回调,由用户自定义
    EventLoopThread(const ThreadInitCallback &cb=ThreadInitCallback(),
        const string &name=string());
    ~EventLoopThread();

    EventLoop *startLoop(); // 核心API
private:
    void threadFunc();
private:
    EventLoop *loop_; // 所管理的事件循环(核心成员)
    bool exiting_; 
    Thread thread_; // 运行loop()的线程(核心成员)
    // 互斥锁与条件变量保证loop_成员被安全地绑定/使用/释放
    mutex mutex_; 
    condition_variable cond_; 
    ThreadInitCallback callback_; // 线程初始化回调
};