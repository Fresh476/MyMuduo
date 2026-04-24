#include <sys/socket.h>
#include <sys/types.h>
#include <netinet/tcp.h>
#include <strings.h>
#include <functional>
#include <errno.h>
#include "TcpConnection.h"
#include "Logger.h"
#include "Socket.h"
#include "Channel.h"
#include "EventLoop.h"

using std::function;
using std::bind;

/*
    CheckLoopNotNull():检验传入的EventLoop对象地址是否为空
    不为空则将返回值交给TcpConnection的构造函数进行构造,否则报错退出
*/
static EventLoop *CheckLoopNotNull(EventLoop *loop){
    if(loop==nullptr){
        LOG_FATAL("%s:%s:%d TcpConnection loop is nullptr!\n",
            __FILE__,__FUNCTION__,__LINE__);
    }
    return loop;
}

/*
    构造函数:接收外部传入的subLoop对象地址和双端地址信息以及客户端套接字,构造当前TcpConnection对象
    构造loop时先检验是否为空,标志位state_置为kConnecting(正在连接),可读标志reading_置为true
    根据客户端套接字sockfd构造socket_成员,根据subLoop和sockfd构造channel_成员,保存双端地址信息
    最后给channel_成员设置一系列回调函数,若发生某类型的事件则调用相应的回调函数进行处理
*/
TcpConnection::TcpConnection(EventLoop *loop,const string &nameArg,int sockfd,
    const InetAddress &localAddr,const InetAddress &peerAddr):
        loop_(CheckLoopNotNull(loop)),name_(nameArg),state_(kConnecting),reading_(true),
        socket_(new Socket(sockfd)),channel_(new Channel(loop,sockfd)),
        localAddr_(localAddr),peerAddr_(peerAddr),
        highWaterMark_(64*1024*1024){
        channel_->setReadCallBack(bind(&TcpConnection::handleRead,this,std::placeholders::_1));
        channel_->setCloseCallBack(bind(&TcpConnection::handleClose,this));
        channel_->setErrorCallBack(bind(&TcpConnection::handleError,this));
        channel_->setWriteCallBack(bind(&TcpConnection::handleWrite,this));
        socket_->setKeepAlive(true);
        //LOG_INFO("TcpConnection ctor[%s] at fd = %d\n",name_.c_str(),sockfd);
}

/*
    析构函数:TcpConnection不持有subLoop,无需手动释放loop_
    socket_和channel_成员通过智能指针进行管理,无需手动释放
    其余栈对象会自动析构,故析构函数无需做任何事
*/
TcpConnection::~TcpConnection(){
    //LOG_INFO("TcpConnection dtor[%s] at fd = %d, state = %d\n",
    //    name_.c_str(),channel_->fd(),(int)state_);
}

/*
    connectEstablished()/connectDestroyed():建立连接/销毁连接
    建立连接的过程:设置标志位+channel_绑定弱智能指针+使能+用户自定义的连接回调
    销毁连接的过程:设置标志位+channel_取消使能+用户自定义的连接回调+从Poller中移除channel_

    使用弱智能指针的原因:channel_成员绑定了TcpConnection对象的回调函数
    假如用户手动释放了该TcpConnection对象,其封装的channel_调用其回调将崩溃
    故channel_成员需要把自己的弱智能指针绑定给当前TcpConnection对象,观测其是否失效
    此段代码可以在Channel.cc中的handleEvent()中得到验证
*/
void TcpConnection::connectEstablished(){
    setState(kConnected); 
    channel_->tie(shared_from_this()); 
    channel_->enableReading(); // 向Poller注册channel的EPOLLIN(可读)事件
    connectionCallback_(shared_from_this());
}

void TcpConnection::connectDestroyed(){
    if(state_==kConnected){
        setState(kDisConnected);
        channel_->disableAll(); // 令channel不再对任何事件感兴趣,从Poller中delete掉
        connectionCallback_(shared_from_this());
    }
    channel_->remove(); // 把channel从Poller中删除
}

/*
    handleRead()/handleWrite()/handleClose()/handleError():供channel_成员绑定的回调函数族
    handleRead():读取接收缓冲区中的数据,读取成功则调用messageCallback_()进行自定义的处理
        若返回值为0说明断开连接,调用handleClose()处理;
        若返回值小于0说明出错,调用handleError()处理
    handleWrite():在channel_可写的前提下,将发送缓冲区中的数据发送出去,然后清空发送缓冲区
        若全部数据均已发送,则取消可写状态,将回调对象writeCompleteCallback_加入任务队列执行
        若连接正在关闭,从当前loop中删除TcpConnection
        其余情况则输出出错信息
    handleClose():设置连接状态+channel_取消使能+用户自定义的连接回调+CloseCallback_ => TcpServer::removeConnection()
    handleError():获取错误码,打印错误日志
    
*/
void TcpConnection::handleRead(Timestamp receiveTime){
    int saveErrno=0; 
    ssize_t n=inputBuffer_.readFd(channel_->fd(),&saveErrno);
    // 有可读事件发生,调用自定义的onMessage()处理
    if(n>0){
        messageCallback_(shared_from_this(),&inputBuffer_,receiveTime);
    }
    // 返回值为0,断开连接
    else if(n==0){
        handleClose();
    }
    // 返回值小于0,出错处理
    else{
        errno=saveErrno;
        LOG_ERROR("TcpConnection::handleRead()\n");
        handleError();
    }
}

void TcpConnection::handleWrite(){
    if(channel_->isWriting()){
        int saveErrno=0;
        ssize_t n=outputBuffer_.writeFd(channel_->fd(),&saveErrno);
        if(n>0){
            outputBuffer_.retrieve(n); 
            if(outputBuffer_.readableBytes()==0){
                channel_->disableWriting();
                // 执行写入数据完毕的回调,把writeCompleteCallback_(this)放入队列执行
                if(writeCompleteCallback_){
                    loop_->queueInLoop(bind(writeCompleteCallback_,shared_from_this()));
                }
                // 如果连接正在关闭,则在当前loop里删除TcpConnection
                if(state_==kDisConnecting){
                    shutDownInLoop();
                }
            }
            else{
                LOG_ERROR("TcpConnection::handleWrite()\n");
            }
        }
    }
    else{
        LOG_ERROR("TcpConnection fd = %d is down, no more writing.\n",channel_->fd());
    }
}

void TcpConnection::handleClose(){
    //LOG_INFO("fd = %d, state = %d\n",channel_->fd(),(int)state_);
    setState(kDisConnected); 
    channel_->disableAll(); 
    TcpConnectionPtr conn(shared_from_this());
    connectionCallback_(conn); 
    closeCallback_(conn); 
}

void TcpConnection::handleError(){
    int optval;
    int err=0;
    socklen_t optlen=sizeof(optval);
    if(::getsockopt(channel_->fd(),SOL_SOCKET,SO_ERROR,&optval,&optlen)<0){
        err=errno;
    }
    else{
        err=optval;
    }
    LOG_ERROR("TcpConnection::handleError() name:%s - SO_ERROR: %d\n",
        name_.c_str(),err);
}

/*
    send():核心API,对外接口,将传入的buf发送给socket_成员绑定的sockfd
    如果当前的线程是loop所在线程,则直接调用sendInLoop()发送
    否则把sendInLoop作为任务加入到任务队列中

    sendInLoop():私有辅助函数,执行发送数据的具体操作
    首先记录已经发送的数据和本次剩余待发送的数据,然后调用write()进行第一次发送,计算剩余待发送的数据
    如果已经全部发送完毕,则将writeCompleteCallback_()加入任务队列,等待执行发送完毕相关的回调
    如果一次没发完,还有剩余数据,则计算剩余待发送的数据长度,并将余下的数据写入发送缓冲区
    同时向channel_注册可写事件,此后只要触发可写事件,就会调用handleWrite()立刻发送

    水位回调的作用:应用写得快,内核发得慢,可能出现发送缓冲区即将填满的情况,导致网络拥塞和数据丢失
    因此如果一次没发完,则检验水位值,若发送缓冲区已达指定水位(数据过多),则启动相应回调进行处理,该回调由用户自定义
*/
void TcpConnection::send(const string &buf){
    if(state_==kConnected){
        if(loop_->isInLoopThread()){
            sendInLoop(buf.c_str(),buf.size());
        }
        else{
            loop_->runInLoop(bind(&TcpConnection::sendInLoop,this,buf.c_str(),buf.size()));
        }
    }
}

void TcpConnection::sendInLoop(const void* data,size_t len){
    ssize_t nwrote=0; // 已经写入的数据
    size_t remaining=len; // 本次剩余发送的数据
    bool faultError=false;
    if(state_==kDisConnected){
        LOG_ERROR("disconnected, give up writing!\n");
        return;
    }
    // 第一次发送数据,先调用::write()尝试全部发送
    if(!channel_->isWriting()&&outputBuffer_.readableBytes()==0){
        nwrote=::write(channel_->fd(),data,len); // 发送
        if(nwrote>=0){
            remaining=len-nwrote; // 计算本次剩余待发送数据
            // 如果全部发送完毕,则执行消息发送完毕的回调,结束本函数
            if(remaining==0&&writeCompleteCallback_){
                loop_->queueInLoop(bind(writeCompleteCallback_,shared_from_this()));
            }
        }
        else{
            nwrote=0;
            // 如果不是因为非阻塞导致的负数返回,说明出错
            if(errno!=EWOULDBLOCK){
                LOG_ERROR("TcpConnection::sendInLoop()\n");
                if(errno==EPIPE||errno==ECONNRESET){
                    faultError=true;
                }
            }
        }
    }
    // 一次没发完,余下数据保存到发送缓冲区并监听可写事件
    if(!faultError&&remaining>0){
        size_t oldLen=outputBuffer_.readableBytes(); 
        // 水位检查
        if(oldLen+remaining>=highWaterMark_&&oldLen<highWaterMark_
            &&highWaterMarkCallback_){
                loop_->queueInLoop(
                    bind(highWaterMarkCallback_,shared_from_this(),oldLen+remaining));
        }
        outputBuffer_.append((char *)data+nwrote,remaining); // 把本次剩余的数据追加到发送缓冲区
        if(!channel_->isWriting()){
            channel_->enableWriting(); // 注册可写事件
        }
    }
}

/*
    shutDown():关闭连接(对外接口),内部封装私有辅助函数shutDownInLoop(),将该方法放入loop_中执行

    shutDownInLoop():关闭连接的具体操作,调用socket_的shutDownWrite()方法关闭服务器套接字的写端
    此时触发EPOLLHUP事件,将激活channel_的连接关闭事件,调用closeCallback_() => handleClose()
*/
void TcpConnection::shutDown(){
    if(state_==kConnected){
        setState(kDisConnecting); 
        loop_->runInLoop(bind(&TcpConnection::shutDownInLoop,shared_from_this()));
    }
}

void TcpConnection::shutDownInLoop(){
    if(!channel_->isWriting()){
        socket_->shutDownWrite(); 
    }
}