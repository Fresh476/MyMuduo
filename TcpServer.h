#pragma once

#include <functional>
#include <memory>
#include <string>
#include <atomic>
#include <unordered_map>
#include "EventLoop.h"
#include "noncopyable.h"
#include "Acceptor.h"
#include "EventLoopThreadPool.h"
#include "Callbacks.h"
#include "TcpConnection.h"
#include "Buffer.h"

using std::unique_ptr;
using std::shared_ptr;
using std::string;
using std::atomic_int;
using std::unordered_map;

/*
    TcpServer类:对外暴露给用户的服务器类,总揽全局,主要作用为:
    1.创建监听套接字,监听并接收客户端连接请求 => 由acceptor_成员负责
    2.启动线程池,对所有的从事件循环进行管理 => 由threadPool_成员负责
    3.使用并管理mainLoop,通过mainLoop给客户端分配subLoop => 由loop_成员负责
    4.保存并管理所有的客户端连接, => 由connections_成员负责
    5.有新连接时/有读写消息时/线程初始化时/消息发送完毕时调用自定义的回调函数 => 由函数对象成员负责

    TcpServer类的主要成员为:
    1.acceptor_:客户端连接接收器,负责Acceptor类的功能
    2.threadPool_:用智能指针封装的线程池,负责启动线程池/创建事件循环线程/创建subLoop对象/接收和执行任务
    3.connections_:用键值对存储所有的TcpConnection客户端连接对象,负责保存和移除客户端连接
    4.connectionCallback_/onMessageCallback_/writeCompleteCallback_/threadInitCallback_:
        回调对象族,均由用户传入,当连接建立或断开时/收到消息时/发送完毕时/线程初始化时调用
    5.name_:服务器的名称

    TcpServer类的主要方法为:
    1.构造函数:接收外部传入的mianLoop对象和监听地址信息构造TcpServer类
    2.析构函数:释放所有的TcpConnection对象
    3.setThreadInitCallback()/setMessageCallback()/setConnectionCallback()/setWriteCompleteCallback():
        设置回调对象的方法族,把用户自定义的回调函数绑定给回调对象族
    4.setthreadNum():设置subLoop的个数,即事件循环线程池中线程的个数
    5.start():核心API,开启服务器,启动线程池,执行acceptor_的listen()方法
    6.newConnection():核心API,新连接到来时的操作,由acceptor_成员回调,
        选择subLoop接收连接,构造TcpConnection对象,设置回调并调用TcpConnection::connectEstablished()建立连接
    7.removeConnection():核心API,对外接口,将removeConnectionInLoop()加入任务队列等待执行
    8.removeConnectionInLoop():执行移除连接的具体操作
*/
class TcpServer: noncopyable{
public:
    using ThreadInitCallback=function<void(EventLoop*)>;
    enum Option{
        kNoReusePort, // 不重用端口
        kReusePort // 重用端口
    };

    TcpServer(EventLoop *loop,
        const InetAddress& listenAddr,
        const string &nameArg,
        Option opt=kNoReusePort);
    ~TcpServer();

    // 设置回调函数
    void setThreadInitCallback(const ThreadInitCallback &cb){threadInitCallBack_=cb;}
    void setMessageCallback(const MessageCallback &cb){messageCallback_=cb;}
    void setConnectionCallback(const ConnectionCallback &cb){connectionCallback_=cb;}
    void setWriteCompleteCallback(const WriteCompleteCallback &cb){writeCompleteCallback_=cb;}

    void setThreadNum(int numThreads); 

    void start(); // 核心API
private:
    void newConnection(int sockfd,const InetAddress& peerAddr); // 核心API 
    void removeConnection(const TcpConnectionPtr& conn); // 核心API
    void removeConnectionInLoop(const TcpConnectionPtr &conn); 
private:
    using ConnectionMap=unordered_map<string,TcpConnectionPtr>;  // key = name
    EventLoop *loop_; // baseLoop
    const string ipPort_; // 把服务器的ip和端口号
    const string name_; // 服务器的名称
    unique_ptr<Acceptor> acceptor_; // 客户端连接接收器(核心成员)
    shared_ptr<EventLoopThreadPool> threadPool_; // 事件循环线程池(核心成员)

    atomic_int started_; // 服务器是否已开启
    int nextConnId_; // 接收到的客户端连接编号(自增)
    ConnectionMap connections_; // 所有的客户端连接(核心成员)

    // 回调函数族(由用户自定义具体的函数并传入)
    ConnectionCallback connectionCallback_; // 有新连接时的回调
    MessageCallback messageCallback_; // 有读写消息时的回调
    WriteCompleteCallback writeCompleteCallback_; // 消息发送完毕时的回调
    ThreadInitCallback threadInitCallBack_; // loop线程初始化的回调
};