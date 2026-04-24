#pragma once

#include <unistd.h>
#include "noncopyable.h"
#include "InetAddress.h"

/*
    Socket类:封装sockfd和与socket相关的一系列API

    Socket类的主要成员为:
    1.sockfd_:通信套接字

    Socket类的主要方法为:
    1.构造函数:接收一个外部传入的套接字,赋值给底层的sockfd_成员
    2.析构函数:在析构函数中关闭该套接字
    3.fd():get方法,获取底层的sockfd_
    4.bindAddress():bind()的封装,根据传入的本地地址信息,将其绑定到套接字sockfd_上
    5.listen():全局listen()的封装,监听来自客户端的连接请求
    6.accept():accept4()的封装,接收客户端的连接请求,获取其地址信息并返回客户端通信套接字(设置为非阻塞)
    7.shutDownWrite():shutdown()的封装,关闭写端
    8.一组set方法:setTcpNoDelay()/setReuseAddr()/setReusePort()/setKeepAlive(),设置套接字的相关选项
*/
class Socket: noncopyable{
public:
    explicit Socket(int fd):sockfd_(fd){} // 防止产生隐式构造
    ~Socket();

    int fd()const{return sockfd_;}

    void bindAddress(const InetAddress &localaddr); 
    void listen(); 
    int accept(InetAddress *peeraddr); 
    void shutDownWrite();

    void setTcpNoDelay(bool on);
    void setReuseAddr(bool on);
    void setReusePort(bool on);
    void setKeepAlive(bool on);
private:
private:
    const int sockfd_;
};
