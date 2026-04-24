#include <sys/types.h>
#include <sys/socket.h>
#include "Acceptor.h"
#include "Logger.h"

/*
    createNonBlocking():封装socket()API创建非阻塞的服务器套接字
*/
static int createNonBlocking(){
    int sockfd=::socket(AF_INET,SOCK_STREAM|SOCK_NONBLOCK|SOCK_CLOEXEC,0);
    if(sockfd<0){
        LOG_FATAL("%s:%s:%d createNonBlocking() sockfd failed, err = %d\n",
            __FILE__,__FUNCTION__,__LINE__,errno);
    }
    return sockfd;
}

/*
    构造函数:接收外部传入的mainLoop对象地址和待绑定的地址信息
    将mainLoop对象的地址绑定给loop_成员,调用createNonBlocking()创建非阻塞套接字并传给acceptSocket_,
    通过外部传入的mainLoop和创建好的服务器套接字sockfd_创建acceptChannel,标志位默认为false
    然后给acceptSocket_设置选项并与目标地址绑定,给acceptChannel_的ReadCallback_绑定Acceptor::handleRead()
    当服务器套接字监听到客户端连接请求时将激活acceptChannel_,调用ReadCallback_()接收客户端套接字
*/
Acceptor::Acceptor(EventLoop *loop,const InetAddress &listenAddr,bool reuseport)
    :loop_(loop),isListening_(false),
    acceptSocket_(createNonBlocking()),
    acceptChannel_(loop_,acceptSocket_.fd()){
    acceptSocket_.setReuseAddr(true);
    acceptSocket_.setReusePort(true);
    acceptSocket_.bindAddress(listenAddr);
    acceptChannel_.setReadCallBack(bind(&Acceptor::handleRead,this));
}

/*
    析构函数:Acceptor对象不拥有loop_成员,不需要释放loop_
    acceptSocket_和acceptChannel_都是局部对象,会自动释放
    但是acceptChannel_还会加入到Poller中,需要取消使能再从Poller中删除
*/
Acceptor::~Acceptor(){
    acceptChannel_.disableAll(); // 不再关注任何事件
    acceptChannel_.remove(); // 从Poller中删除服务端的Channel
}

/*
    handleRead():核心API,用于接收客户端套接字,绑定给acceptChannel_进行回调
    调用acceptSocket_的accept()方法填写对端地址信息并返回客户端套接字
    若成功获取了客户端套接字,则通过newConnectionCallback_成员进行处理
    该回调函数将调用TcpServer::newConnection(),选择一个可用的subLoop进行监听
*/
void Acceptor::handleRead(){
    InetAddress peeraddr;
    int connfd=acceptSocket_.accept(&peeraddr);
    // 成功则回调,失败则关闭 
    if(connfd>=0){
        if(newConnectionCallback_){
            newConnectionCallback_(connfd,peeraddr);
        }
        else{
            ::close(connfd);
        }
    }
    else{
        LOG_ERROR("%s:%s:%d accept err: %d.\n",
            __FILE__,__FUNCTION__,__LINE__,errno);
            // 可能是服务器达到上限
            if(errno==EMFILE){
                LOG_ERROR("%s:%s:%d sockfd reached limit!\n",
                    __FILE__,__FUNCTION__,__LINE__);
            }
    }
}

/*
    listen():启动对服务器套接字的监听
    调用acceptSocket_的listen()方法启动监听,并把acceptChannel_使能(加入Poller)
    此后当有客户端连接请求,acceptChannel_将被激活,调用ReadCallback_() => Acceptor::handleRead()
*/
void Acceptor::listen(){
    isListening_=true; 
    acceptSocket_.listen(); 
    acceptChannel_.enableReading(); 
}