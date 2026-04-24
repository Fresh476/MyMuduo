#pragma once

#include <memory>
#include <string>
#include <atomic>
#include "noncopyable.h"
#include "InetAddress.h"
#include "Callbacks.h"
#include "Buffer.h"
#include "Timestamp.h"

using std::unique_ptr;
using std::shared_ptr;
using std::enable_shared_from_this;
using std::string;
using std::atomic_int;

class EventLoop;
class Channel;
class Socket;

/*
    TcpServer => 运行Acceptor => 有新用户连接到来,通过accept()拿到客户端的fd
    => TcpConnection 设置回调 => 构造Channel => 注册到Poller => 事件发生时执行Channel的回调
*/

/*
    TcpConnection:管理客户端与服务器的连接,一个TcpConnection对象就是本机视角的一条连接
    当TcpConnection由服务器创建时,将客户端视为对端;反之将服务器视为对端
    由于本网络库只在服务器视角进行开发,故将客户端作为对端

    TcpConnection的主要成员为:
    1.loop_:当前客户端被分配到的某个subLoop的地址
    2.inputBuffer_:接收缓冲区,用于接收并存储来自服务器的数据
    3.outputBuffer_:发送缓冲区,用于保存向服务器发送的数据
    4.socket_:存储与客户端通信的客户端套接字(服务器视角),用智能指针封装(唯一持有)
    5.channel_:存储socket_对应的Channel,包含socket_.fd()、要监听的事件类型和相关的回调,智能指针封装(唯一持有)
    6.connectionCallback_/messageCallback_/writeCompleteCallback_/highWaterMarkCallback_/closeCallback_:
        回调函数族,其中closeCallback_绑定TcpServer::removeConnection(),其余由用户自定义绑定的回调函数
    7.localAddr_/peerAddr_:本机的地址信息/对端的地址信息
    8.state_:连接的状态,枚举{已断开,正在连接,已连接,正在断开}
    9.highWaterMark_:水位标志,当缓冲区中的数据超过该值,则触发水位回调进行流量管理(待扩展)

    TcpConnection的主要方法为:
    1.构造函数:通过外部传入的subLoop地址/sockfd/本机+对端地址信息构造TcpConnection对象
    2.send():核心API,将传入的string发送给socket_指定的对端
    3.shutDown():对外接口,关闭连接
    4.connectEstablished()/connectDestroyed():核心API,连接建立/连接销毁的方法,把channel_使能/取消使能并删除
    5.getLoop()/name()/localAddr()/peerAddr()/connected():一组get方法,返回底层的相应成员
    6.setCloseCallback()/setConnectionCallback()/setMessageCallback()/setHighWaterCallback()/setWriteCompleteCallback():
        一组设置回调函数的方法族,其中closeCallback_绑定TcpServer::removeConnection(),其余由用户自定义回调
    7.handleRead()/handleWrite()/handleClose()/handleError():核心回调函数族,供channel_成员绑定
    8.sendInLoop():私有辅助函数,在当前线程中执行发送数据的操作
    9.shutDownInLoop():私有辅助函数,在当前线程中关闭连接
    10.setState():set方法,设置标志位的状态
*/
class TcpConnection: noncopyable,public enable_shared_from_this<TcpConnection>{
public:
    TcpConnection(EventLoop *loop,const string &nameArg,int sockfd,
        const InetAddress &localAddr,const InetAddress &peerAddr);
    ~TcpConnection();

    EventLoop *getLoop()const{return loop_;} 
    const string &name()const{return name_;} 
    const InetAddress& localAddr()const{return localAddr_;} 
    const InetAddress& peerAddr()const{return peerAddr_;} 
    bool connected()const{return state_==kConnected;} 

    void connectEstablished(); 
    void connectDestroyed(); 
    void send(const string &buf); // 核心API
    void shutDown();

    // 设置回调函数的一组方法
    void setCloseCallback(const CloseCallback &cb) {closeCallback_=cb;}
    void setConnectionCallback(const ConnectionCallback &cb){connectionCallback_=cb;}
    void setMessageCallback(const MessageCallback& cb){messageCallback_=cb;}
    void setHighWaterMarkCallback(const HighWaterMarkCallback &cb,size_t highWaterMark){
        highWaterMarkCallback_=cb;
        highWaterMark_=highWaterMark;
    }
    void setWriteCompleteCallback(const WriteCompleteCallback& cb){writeCompleteCallback_=cb;}
private:
    enum StateE {kDisConnected,kConnecting,kConnected,kDisConnecting}; 
    void setState(StateE state){state_=state;} 
    
    // 回调函数族,供channel_绑定
    void handleRead(Timestamp receiveTime);
    void handleWrite();
    void handleClose();
    void handleError();

    void sendInLoop(const void *data,size_t len); 
    void shutDownInLoop(); 
private:
    EventLoop *loop_; // 当前客户端被分配到的subLoop(核心成员)
    string name_; // 连接的名称
    atomic_int state_; // 连接的状态
    bool reading_; // 是否可读

    unique_ptr<Socket>socket_; // 客户端(对端)的Socket(核心成员)
    unique_ptr<Channel>channel_; // 客户端(对端)的Channel(核心成员)

    const InetAddress localAddr_; // 本机地址信息
    const InetAddress peerAddr_; // 对端的地址信息

    ConnectionCallback connectionCallback_; // 有新连接时的回调(核心成员)
    MessageCallback messageCallback_; // 有读写消息时的回调(核心成员)
    WriteCompleteCallback writeCompleteCallback_; // 消息发送完毕时的回调(核心成员)
    HighWaterMarkCallback highWaterMarkCallback_; // 水位标志
    CloseCallback closeCallback_; // 连接关闭时的回调(核心成员)

    size_t highWaterMark_; // 水位(数据量)

    Buffer inputBuffer_; // 读缓冲区(核心成员)
    Buffer outputBuffer_; // 写缓冲区(核心成员)
};
 