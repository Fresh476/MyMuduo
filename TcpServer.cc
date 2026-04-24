#include "TcpServer.h"
#include "Logger.h"
#include <string.h>

/*
    CheckLoopNotNull():构造TcpServer对象需要外部传入一个mainLoop对象的地址,该地址不能为空
    本函数用于检验传入的loop是否为空指针,若为空则报错退出
*/
static EventLoop* CheckLoopNotNULL(EventLoop *loop){
    if(loop==nullptr){
        LOG_FATAL("%s:%s:%d main loop is nullptr!\n",
            __FILE__,__FUNCTION__,__LINE__);
    }
    return loop;
}

/*
    构造函数:接收外部传入的mainLoop对象/监听地址/服务器名称/重用端口选项,构造TcpServer对象
    把mianLoop对象绑定给loop_成员,记录服务器的ip+port信息和服务器名称name_,
    用mainLoop和监听地址构造acceptor_成员,用mainLoop和服务器名称name_构造threadPool_成员
    回调对象默认置空,最后给acceptor_的newConnectionCallback_成员绑定TcpServer::newConnection()
*/
TcpServer::TcpServer(EventLoop *loop,
    const InetAddress &listenAddr,
    const string &nameArg,
    Option opt)
    :loop_(CheckLoopNotNULL(loop)),
    ipPort_(listenAddr.toIpPort()),
    name_(nameArg),
    acceptor_(new Acceptor(loop,listenAddr,opt==kReusePort)),
    threadPool_(new EventLoopThreadPool(loop_,name_)),
    connectionCallback_(),
    messageCallback_(),
    nextConnId_(1),
    started_(0){
    acceptor_->setNewConnectionCallback(
        bind(&TcpServer::newConnection,this,std::placeholders::_1,std::placeholders::_2));
}

/*
    析构函数:TcpServer对象不持有mainLoop,无需手动释放loop_
    使用智能指针管理线程池对象threadPool_和接收器对象acceptor_,无需手动释放
    connections_对象本身会自动释放,但是其存储的TcpConnection对象需要手动销毁,
    因此遍历connections_容器,释放每个TcpConnection成员.需要注意的是map容器一边遍历一边删除会导致迭代器失效
    因此使用一个局部智能指针对象接住当前访问的对象,调用其reset()方法解除与底层TcpConnection对象的绑定
    然后把TcpConnection::connectDestroyed()加入任务队列等待执行连接的销毁操作 
    最后该局部智能指针对象出作用域会自动析构,此时会自动释放底层的TcpConnection对象所占内存
*/
TcpServer::~TcpServer(){
    for(auto &item:connections_){
        TcpConnectionPtr conn(item.second); 
        item.second.reset(); // 容器内当前对象解除与底层TcpConnection对象的绑定
        conn->getLoop()->runInLoop(bind(&TcpConnection::connectDestroyed,conn));
    } // 出右括号,局部对象conn自动析构
}

/*
    setThreadNum():设置subLoop的个数,即事件循环线程池中线程的个数
*/
void TcpServer::setThreadNum(int numThreads){
    threadPool_->setThreadNum(numThreads); 
}

/*
    start():核心API,开启服务器监听(一个TcpServer只能启动一次)
    令线程池对象threadPool_启动,调用其start()方法,然后执行acceptor_的listen()方法监听客户端连接请求
*/
void TcpServer::start(){
    if(started_++==0){
        threadPool_->start(threadInitCallBack_);
        loop_->runInLoop(bind(&Acceptor::listen,acceptor_.get()));
    }
}

/*
    newConnection():核心API,接收客户端连接请求,由acceptor_成员回调
    先通过轮询算法选择一个可用的subLoop,用ioLoop记录,设置该连接的名称并保存其地址信息
    然后根据客户端sockfd ioLoop name localAddr peerAddr等信息构造TcpConnection对象,用智能指针封装
    把该对象保存到connections_中,设置相应的回调,最后把TcpConnection::connectionEstablished()加入队列等待执行 
*/
void TcpServer::newConnection(int sockfd,const InetAddress& peerAddr){
    // 轮询算法,选择一个subLoop
    EventLoop *ioLoop=threadPool_->getNextLoop(); 

    char buf[64]={0};
    snprintf(buf,sizeof(buf),"-%s#%d",ipPort_.c_str(),nextConnId_); 
    ++nextConnId_;
    string connName=name_+buf; 
    LOG_INFO("TcpServer::newConnection() [%s] - new connection [%s] from %s",
        name_.c_str(),connName.c_str(),ipPort_.c_str());
    sockaddr_in local;
    memset(&local,0,sizeof(local));
    socklen_t addrlen=sizeof(local);
    if(::getsockname(sockfd,(sockaddr*)&local,&addrlen)<0){
        LOG_ERROR("sockets::getLocalAddr().\n");
    }
    InetAddress localAddr(local);

    // 创建TcpConnection连接对象
    TcpConnectionPtr conn(new TcpConnection(ioLoop,connName,sockfd,localAddr,peerAddr));
    connections_[connName]=conn; 
    // TcpServer => TcpConnection => Channel => Poller => notify Channel调用回调
    conn->setConnectionCallback(connectionCallback_);
    conn->setMessageCallback(messageCallback_);
    conn->setWriteCompleteCallback(writeCompleteCallback_);
    conn->setCloseCallback(bind(&TcpServer::removeConnection,this,std::placeholders::_1));
    // 最后执行TcpConnection::connectEstablished()
    ioLoop->runInLoop(bind(&TcpConnection::connectEstablished,conn));
}

/*
    removeConnection()/removeConnectionInLoop():从TcpServer中移除指定的TcpConnection
    removeConnection():核心API,外部接口,将removeConnectionInLoop()加入队列等待执行
    removeConnectionInLoop():实际执行的操作,先从connections_中删除conn
    再把销毁连接的方法TcpConnection::connectDestroyed()加入队列等待执行

*/
void TcpServer::removeConnection(const TcpConnectionPtr &conn){
    loop_->runInLoop(bind(&TcpServer::removeConnectionInLoop,this,conn));
}

void TcpServer::removeConnectionInLoop(const TcpConnectionPtr &conn){
    LOG_INFO("TcpServer::removeConnectionInLoop() [%s] - connection %s",
        name_.c_str(),conn->name().c_str());
    connections_.erase(conn->name()); // 先把TcpConnection对象从map中删除
    EventLoop *ioLoop=conn->getLoop(); // 获取TcpConnection对象所在的loop
    ioLoop->queueInLoop(bind(&TcpConnection::connectDestroyed,conn));
}