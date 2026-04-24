#include "EventLoop.h"
#include "EventLoopThread.h"

/*
    构造函数:接收外部传入的线程初始化回调对象cb和线程名字
    loop_成员默认置空,退出标志位置为false,mutex_和cond_均使用默认构造,将cb赋给callback_
    同时将线程函数threadFunc绑定给thread_成员并设置线程名称
    注意:先在thread_中创建EventLoop对象,把该对象绑定给loop_成员,唤醒startLoop(),再执行loop()方法
*/
EventLoopThread::EventLoopThread(
    const ThreadInitCallback &cb,const string &name):
    loop_(nullptr),exiting_(false),
    thread_(std::bind(&EventLoopThread::threadFunc,this),name),
    mutex_(),cond_(),callback_(cb){
}

/*
    析构函数:将退出标志位置为true,只要loop_有效就调用其quit()方法结束循环,然后等待thread_结束
*/
EventLoopThread::~EventLoopThread(){
    exiting_=true; // 将退出标志位置为true
    // 如果管理的EventLoop对象不为空,即还在执行loop,则令其退出,并等待线程函数执行完毕
    if(loop_!=nullptr){
        loop_->quit();
        thread_.join();
    }
}

/*
    threadFunc():thread_成员要执行的线程函数
    在该函数中首先创建EventLoop对象loop并绑定到loop_成员,唤醒startLoop()获取loop的地址,然后执行loop()方法
    访问loop_成员时存在竞态条件,需要加锁;同时startLoop()会阻塞等待loop_成员绑定,因此需要唤醒
    当loop()方法执行完毕,局部的loop对象自动析构,将loop_成员置空(同样需要加锁)
*/
void EventLoopThread::threadFunc(){
    EventLoop loop;
    if(callback_){
        callback_(&loop);
    }
    // 锁保护段
    {
        unique_lock<mutex>lock(mutex_);
        loop_=&loop; // 记录执行loop()方法的loop对象的地址,保存到loop_成员
        cond_.notify_one(); // 唤醒startLoop返回loop的地址
    }
    loop.loop(); 
    // loop()执行完毕,局部loop对象自动析构
    unique_lock<mutex>lock(mutex_);
    loop_=nullptr; 
}

/*
    startLoop():外部调用接口,实现thread与EventLoop的协同工作,保证正确的同步顺序
    完成启动线程 => 创建EventLoop => 绑定loop_ => 返回loop_ => 执行loop() => 重置loop_的完整流程
    其中创建EventLoop/绑定loop_/执行loop()/重置loop_的部分封装在线程函数threadFunc中,调用thread_.start()完成
    startLoop()函数体负责阻塞等待loop_成员被绑定到执行loop()的EventLoop对象上,然后返回其地址供外部使用
*/
EventLoop* EventLoopThread::startLoop(){
    thread_.start(); // 执行threadFunc()
    EventLoop *loop=nullptr;
    // 锁保护段,阻塞等待loop_成员被绑定到执行loop()方法的EventLoop对象上 
    {
        unique_lock<mutex>lock(mutex_);
        while(loop_==nullptr){
            cond_.wait(lock);
        }
        loop=loop_; 
    }
    return loop; 
}