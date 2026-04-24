#pragma once

#include <functional>
#include "noncopyable.h"
#include "InetAddress.h"
#include "Socket.h"
#include "Channel.h"

using std::function;
using std::bind;

class EventLoop;

/*
    Acceptor:接收器类,是TcpServer的核心成员,负责接收来自客户端的连接请求

    Acceptor类的主要成员为:
    1.loop_:服务器使用的负责接收客户端连接的mainLoop对象的地址
    2.acceptSocket_:服务器使用的用于监听客户端连接的套接字对象,封装sockfd
    3.acceptChannel_:服务器使用的用于监听连接请求的Channel,其封装sockfd并绑定Acceptor::handleRead()
    4.newConnectionCallback_:用于处理新连接请求的回调函数对象,绑定TcpServer::newConnection()
    5.标志位isListening_:服务器是否已经处于已监听状态

    Acceptor类的主要方法为:
    1.构造函数:通过外部传入的mianLoop地址/监听的地址信息/重用端口标志构造Acceptor对象
    2.析构函数:取消acceptChannel_对任何事件的关注,并将acceptChannel_从Poller中移除
    3.handleRead():供acceptChannel_绑定的回调函数,当新连接到来时作为回调函数调用
    4.listen():令acceptSocket_执行listen()方法启动监听,并对acceptChannel_使能(加入Poller)
    5.listening():get方法,返回isListening_
    6.setNewConnectionCallback():set方法,给回调成员newConnectionCallback_绑定回调函数
*/
class Acceptor:noncopyable{
public:
    using newConnectionCallback=function<void(int,const InetAddress&)>;
    Acceptor(EventLoop *loop,const InetAddress& listenAddr,bool reuseport);
    ~Acceptor();

    void listen(); 

    bool listening()const{return isListening_;}
    void setNewConnectionCallback(const newConnectionCallback &cb){
        newConnectionCallback_=cb;
    };
private:
    void handleRead();
private:
    EventLoop *loop_; // mainLoop(核心成员)
    Socket acceptSocket_; // 服务器端套接字(核心成员)
    Channel acceptChannel_; // 服务器的Channel(核心成员)
    newConnectionCallback newConnectionCallback_; // 处理新连接的回调函数对象(核心成员)
    bool isListening_; // 是否处于监听状态
};