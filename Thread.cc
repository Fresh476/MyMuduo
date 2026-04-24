#include <semaphore.h>
#include "Thread.h"
#include "CurrentThread.h"

/*
    静态成员类外初始化:已创建的线程数量为0
*/
atomic_int Thread::numCreated_(0);

/*
    构造函数:根据外部传入的线程函数对象和线程名构造Thread对象
    把传入的线程函数对象移动给func_成员,并设置默认名称
*/
Thread::Thread(ThreadFunc func,const string &name):
    started_(false),joined_(false),tid_(0),
    func_(move(func)),name_(name){
    setDefaultName();
}

/*
    析构函数:Thread类只拥有thread_成员,该成员通过智能指针管理,无需手动释放
    但在thread_已启动且未join()的情况下,Thread对象析构时要调用其detach()方法
*/
Thread::~Thread(){
    if(started_&&!joined_){
        thread_->detach(); 
    }
}

/*
    setDefaultName():给线程设置名字,默认采用序号作为名字
*/
void Thread::setDefaultName(){
    int num=++numCreated_;
    if(name_.empty()){
        char buf[32]={0};
        snprintf(buf,sizeof(buf),"Thread %d",num);
        name_=buf;
    }
}

/*
    start():核心API,开启线程,设置标志位,new一个线程对象绑定给thread_成员并记录其tid,在该对象中执行func_()
    需要注意的是创建线程对象与start()返回的动作可能不同步,必须等待其tid已被记录,start()才能返回
*/
void Thread::start(){
    started_=true;
    sem_t sem;
    sem_init(&sem,false,0);
    // 创建线程对象 => 记录其tid(此后才能从start()返回) => 执行func_()
    thread_=shared_ptr<thread>(new thread( [&] () {
        tid_=CurrentThread::tid();
        sem_post(&sem); 
        func_(); 
    } )); 
    sem_wait(&sem);
}

/*
    join():封装thread::join()
*/
void Thread::join(){
    joined_=true;
    thread_->join();
}