#include <sys/socket.h>
#include <sys/types.h>
#include <netinet/tcp.h>
#include <strings.h>
#include <stdlib.h>
#include <string.h>
#include "Socket.h"
#include "Logger.h"

/*
    析构函数:Socket类负责实现对sockfd_的管理,在析构函数中关闭sockfd_
*/
Socket::~Socket(){
    close(sockfd_);
}

/*
    bindAddress():bind()的封装
*/
void Socket::bindAddress(const InetAddress &localaddr){
    if(bind(sockfd_,(sockaddr*)localaddr.getSockAddr(),sizeof(sockaddr_in))!=0){
        LOG_FATAL("bind sockfd: %d failed.\n",sockfd_);
    }
}

/*
    listen():全局listen()的封装
*/
void Socket::listen(){
    if(::listen(sockfd_,1024)!=0){
        LOG_FATAL("listen sockfd: %d failed.\n",sockfd_);
    }
}

/*
    accept():accept4()的封装,其中peeraddr是输出参数,存储客户端的地址信息
    调用accept4()接收客户端连接,并将客户端套接字设置为非阻塞,返回该套接字
*/
int Socket::accept(InetAddress *peeraddr){
    sockaddr_in addr;
    socklen_t len=sizeof(addr);
    memset(&addr,0,sizeof(addr));
    int connfd=::accept4(sockfd_,(sockaddr*)&addr,&len,SOCK_NONBLOCK|SOCK_CLOEXEC);
    if(connfd>=0){
        peeraddr->setSockAddr(addr); 
    }
    return connfd;
}

/*
    shutDownWrite():shutdown()的封装,关闭写端
*/
void Socket::shutDownWrite(){
    if(::shutdown(sockfd_,SHUT_WR)<0){
        LOG_ERROR("shutDownWrite() error.\n");
    }
}

/*
    一组set方法,设置套接字的部分选项
*/
void Socket::setKeepAlive(bool on){
    int optval=on?1:0;
    ::setsockopt(sockfd_,SOL_SOCKET,SO_KEEPALIVE,&optval,sizeof(optval));
}

void Socket::setReuseAddr(bool on){
    int optval=on?1:0;
    ::setsockopt(sockfd_,SOL_SOCKET,SO_REUSEADDR,&optval,sizeof(optval));
}

void Socket::setReusePort(bool on){
    int optval=on?1:0;
    ::setsockopt(sockfd_,SOL_SOCKET,SO_REUSEPORT,&optval,sizeof(optval));
}

void Socket::setTcpNoDelay(bool on){
    int optval=on?1:0;
    ::setsockopt(sockfd_,IPPROTO_TCP,TCP_NODELAY,&optval,sizeof(optval));
}