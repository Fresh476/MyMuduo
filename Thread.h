#pragma once

#include <functional>
#include <thread>
#include <memory>
#include <string>
#include <atomic>
#include "noncopyable.h"

using std::function;
using std::string;
using std::unique_ptr;
using std::shared_ptr;
using std::thread;
using std::move;
using std::atomic_int;

/*
    Thread:自定义线程类,实现对线程更具体更精细的设置
    不使用原生线程类thread的原因:需要自定义线程函数执行的位置,而不是定义thread对象后就立即启动线程

    Thread类的主要成员为:
    1.thread_:用智能指针封装的thread类对象,以便于自定义线程函数执行的位置
    2.func_:待执行的线程函数,绑定EventLoopThread::threadFunc()
    3.tid_:执行func_的线程ID
    4.name_:线程的名称
    5.标志位started_/joined_:标志线程是否启动/是否已调用join()
    6.numCreated_:静态成员,表示已经创建了几个线程

    Thread类的主要方法为:
    1.构造函数:根据传入的线程函数对象和线程名称构造Thread对象
    2.析构函数:对已开启且未join()的线程调用detach()
    3.setDefaultName():给线程设置名字
    4.start():new一个thread对象绑定给thread_成员,在该线程对象中执行func_()
    5.join():对thread_线程调用join()
    6.started()/tid()/name()/numCreated():一组get方法,返回底层封装的对应成员
*/
class Thread: noncopyable{
public:
    using ThreadFunc=function<void()>;

    explicit Thread(ThreadFunc func,const string& name=string());
    ~Thread();

    void start(); // 开启线程,核心API
    void join(); // 设置为阻塞状态

    bool started()const {return started_;} // 验证线程是否已开启
    pid_t tid()const {return tid_;} // 获取执行线程函数的子线程的tid
    const string &name()const{return name_;} // 获取当前线程的名称
    static int numCreated(){return numCreated_;} // 已经创建了几个线程
private:
    void setDefaultName(); // 设置线程的默认名称
private:
    bool started_; // 线程是否启动
    bool joined_; // 是否设置为join
    shared_ptr<thread>thread_; // 执行func_的线程(核心成员)
    pid_t tid_; // 执行func_的子线程的tid(核心成员)
    ThreadFunc func_; // 待执行的线程函数(核心成员) => EventLoopThread::threadFunc()
    string name_; // 当前线程的名称
    static atomic_int numCreated_; // 已经创建了几个线程
};