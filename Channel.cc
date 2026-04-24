/*
    本设计基于Linux下的epoll库,需要使用到epoll相关的API和宏
    #include <sys/epoll.h>

    // 核心事件宏
    #define EPOLLIN     0x001   // 可读事件
    #define EPOLLPRI    0x002   // 紧急数据可读
    #define EPOLLOUT    0x004   // 可写事件
    #define EPOLLERR    0x008   // 错误事件
    #define EPOLLHUP    0x010   // 挂起事件
    #define EPOLLRDHUP  0x2000  // 对端关闭连接

    // 控制事件
    #define EPOLLET     0x80000000  // 边缘触发模式
    #define EPOLLONESHOT 0x40000000 // 一次性事件
    #define EPOLLWAKEUP  0x20000000 // 唤醒事件
*/
#include <sys/epoll.h>
#include "Channel.h"
#include "EventLoop.h"
#include "Logger.h"

/*
    Channel类有三个静态常量成员:kNoneEvent/kReadEvent/kWriteEvent
    分别表示三种事件类型的组合:不监听任何事件类型/监听可读事件和紧急事件/监听可写事件
*/
const int Channel::kNoneEvent=0;
const int Channel::kReadEvent=EPOLLIN|EPOLLPRI;
const int Channel::kWriteEvent=EPOLLOUT;

/*
    构造函数:接收一个外部传入的EventLoop对象loop的地址和一个外部传入的套接字fd
    把loop和fd分别绑定给底层的loop_和fd_,待监听事件和已发生事件均置空,
    状态index_置为-1(未添加),tied_置为false(未绑定)
*/
Channel::Channel(EventLoop *loop,int fd)
    :loop_(loop),fd_(fd),events_(0),revents_(0),index_(-1),tied_(false){
}

/*
    析构函数:Channel本身不拥有loop和fd,不需要手动释放,什么也不做
*/
Channel::~Channel(){}

/*
    update()/remove():实现Poller对Channel的管理(更新/删除)
    由于Channel不能直接操作Poller,需要委托loop进行相应的update()和remove()
    故在update()和remove()中调用的是loop_的updateChannel()和removeChannel()
    loop_将调用其底层的Poller对象的相应方法,执行epoll_ctl()进行更新/修改/删除操作
*/
void Channel::update(){
    loop_->updateChannel(this);
}

void Channel::remove(){
    loop_->removeChannel(this);
}

/*
    handleEvent()/handleEventWithGuard():
    实现Channel的核心机制:根据已发生的事件类型调用对应的回调函数,对事件进行处理
    上层对象将调用Channel::handleEvent(),而在handleEvent()中调用底层的handleEventWithGuard()

    handleEvent():先检查弱智能指针观测的上层TcpConnection对象是否释放
    若其有效,则通过检测,在handleEventWithGuard()中进行回调

    handleEventWithGuard():对成员revents_进行检验,获取已发生的事件的类型
    如果是可读事件,调用ReadCallback_() => TcpConnection::handleRead()
    如果是可写事件,调用WriteCallback_() => TcpConnection::handleWrite()
    如果是错误事件,调用ErrorCallback_() => TcpConnection::handleError()
    如果是关闭事件,调用CloseCallback_() => TcpConnection::handleClose()
*/
void Channel::handleEvent(Timestamp receiveTime){
    if(tied_){ 
        shared_ptr<void> guard=tie_.lock(); 
        if(guard){ 
            handleEventWithGuard(receiveTime);
        }
        // 如果guard为nullptr,说明对象已销毁,什么都不做
    }
    else{
        handleEventWithGuard(receiveTime);
    }
}

void Channel::handleEventWithGuard(Timestamp receiveTime){
    //LOG_INFO("Channel handleEvent revents: %d\n",revents_); // 打印日志
    if( (revents_&EPOLLHUP) && !(revents_&EPOLLIN) ){ 
        if(closeCallBack_){
            closeCallBack_();
        }
    }
    if(revents_ & EPOLLERR){ 
        if(errorCallBack_){
            errorCallBack_();
        }
    }
    if(revents_&(EPOLLIN|EPOLLPRI)){
        if(readCallBack_){
            readCallBack_(receiveTime);
        }
    }
    if(revents_&EPOLLOUT){
        if(writeCallBack_){
            writeCallBack_();
        }
    }
}

/*
    tie():解决上层对象TcpConnection被用户释放,底层的Channel调用绑定该对象的回调导致的野指针问题
    使用一个弱智能指针weak_ptr绑定上层TcpConnection对象,并将标志位置为true
    在处理事件的handleEvent()方法中,将优先检测该弱智能指针是否有效
    由TcpConnection::connectEstablish()调用,连接建立时即启动监视
*/
void Channel::tie(const shared_ptr<void>&obj){
    tie_ = obj; 
    tied_=true; 
}


