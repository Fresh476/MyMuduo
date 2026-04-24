#pragma once

#include <memory>
#include <functional>
#include "noncopyable.h"
#include "Timestamp.h"

using std::function;
using std::move;
using std::weak_ptr;
using std::shared_ptr;
using std::unique_ptr;

class EventLoop;

/*
    Channel(通道)类相当于文件描述符的“保姆”,其主要成员为:
    1.所监听的文件描述符fd
    2.要监听的事件类型集合events
    3.该fd上发生事件后,返回的已发生事件类型集合revents
    4.发生可读/可写/关闭/错误等事件后,对应的回调函数族 ReadCallback/WriteCallback/CloseCallback/ErrorCallback
    5.该fd所属的事件循环loop
    6.Channel在Poller中的状态位index:-1(未添加)/1(已添加)/2(已删除)

    Channel类的主要成员方法为:
    1.构造函数:根据传入的loop和文件描述符fd构造Channel对象
    2.setReadCallback/setWriteCallback/setCloseCallback/setErrorCallback:设置4个回调函数的方法
    3.handleEvent():核心API,处理已发生的事件,根据其类型调用对应的回调函数
    4.enableReading()/disableReading()/enableWriting()/disableWriting()/disableAll():
        使能/禁止某个类型的事件,设置对应的events标志位,并从Poller上更新
    5.remove()/update():将自己从Poller中更新/删除的方法
        需要注意的是Channel无法自己操作Poller,必须借助loop成员调用对应的updateChannel()和removeChannel()
    6.fd()/events()/index()/ownerLoop():get系列方法,获取底层封装的fd_/events_/index_/loop_
    7.set_revents()/set_index():set系列方法,设置revents_和index_的值

    为了避免上层的TcpConnection对象移除后调用Channel的回调函数,由于上层对象已销毁导致的野指针错误,
    引入一个weak_ptr成员和一个tie()方法,用于监视上层TcpConnection对象是否已销毁,当其有效才会在handleEvent()中执行回调
    该函数将在TcpConnection::connectEstablish()中调用,即连接建立时开始监视上层TcpConnection对象
*/

/*
    Channel类的回调函数链: "=>"表示绑定关系
    Channel::ReadCallback_ => TcpConnection::handleRead()/EventLoop::handleRead()/Acceptor::handleRead()
    Channel::WriteCallback => TcpConnection::handleWrite()
    Channel::closeCallback => TcpConnection::handleClose()
    Channel::ErrorCallback => TcpConnection::handleError()
*/

class Channel: noncopyable {
public:
    using EventCallBack=function<void()>; // 事件回调
    using ReadEventCallBack=function<void(Timestamp)>; // 只读事件的回调
public:
    // 构造函数
    Channel(EventLoop *loop,int fd);
    ~Channel();

    // fd得到Pooler通知后处理事件(调用相应的回调方法),核心API
    void handleEvent(Timestamp receiveTime);

    // 设置回调函数对象
    void setReadCallBack(ReadEventCallBack cb) {readCallBack_=move(cb);}
    void setWriteCallBack(EventCallBack cb) {writeCallBack_=move(cb);}
    void setCloseCallBack(EventCallBack cb) {closeCallBack_=move(cb);}
    void setErrorCallBack(EventCallBack cb) {errorCallBack_=move(cb);}

    // 当Channel被手动remove掉,不能再执行回调操作
    void tie(const shared_ptr<void>&obj);

    // get系列方法
    int fd()const{return fd_;} // 获取监听的描述符fd
    int events()const{return events_;} // 获取fd感兴趣的事件
    int index()const {return index_;} 
    EventLoop* ownerloop()const {return loop_;}
    // set系列方法
    void set_revents(int revt){revents_=revt;} // 设置返回的事件
    void set_index(int idx) {index_=idx;}

    //返回fd当前的事件状态
    bool isNoneEvent()const {return events_==kNoneEvent;} // fd有没有注册感兴趣的事件
    bool isReading()const {return events_ & kReadEvent;}; // fd有没有注册感兴趣的读事件
    bool isWriting()const {return events_ & kWriteEvent;} // fd有没有注册感兴趣的写事件

    // 设置fd相应的事件状态(使能/禁止)(核心API)
    void enableReading() {events_ |= kReadEvent; update();} // 使fd对读事件感兴趣
    void disableReading() {events_ &= ~kReadEvent;update();} // 使fd对读事件不感兴趣
    void enableWriting() {events_ |= kWriteEvent;update();} // 使fd对写事件感兴趣
    void disableWriting() {events_ &= ~kWriteEvent; update();} // 使fd对写事件不感兴趣
    void disableAll() {events_ = kNoneEvent; update();} // 使fd对所有事件都不感兴趣

    // 从Poller中移除当前Channel(核心API)
    void remove();
private:
    void update(); // 从Poller上更新当前Channel的信息
    void handleEventWithGuard(Timestamp receiveTime); // handleEvent()的底层实现
private:
    static int const kNoneEvent; // 没有任何事件
    static int const kReadEvent; // 读事件
    static int const kWriteEvent; // 写事件

    EventLoop *loop_; // 当前Channel所属的事件循环

    const int fd_; // 所绑定的文件描述符fd(核心成员)
    int events_; // 当前fd感兴趣的事件类型集合(核心成员)
    int revents_; // Pooler返回的fd上发生的事件类型集合(核心成员)
    int index_; // 当前Channel的状态

    weak_ptr<void> tie_; // 用于观测上层TcpConnection对象是否释放的弱智能指针
    bool tied_; // 标志弱智能指针是否已绑定TcpConnection对象
    
    // 回调函数对象族
    ReadEventCallBack readCallBack_; 
    EventCallBack writeCallBack_;
    EventCallBack closeCallBack_;
    EventCallBack errorCallBack_;
};