#include <mymuduo/TcpServer.h>
#include <mymuduo/Logger.h>
#include <string>

using std::string;

// 回声服务器
class EchoServer{
public:
    EchoServer(EventLoop *loop,const InetAddress &addr,const string &name)
        :server_(loop,addr,name),loop_(loop){
        // 注册回调函数
        // 对于连接建立/断开事件,绑定EchoServer::onConnection()
        server_.setConnectionCallback(
            bind(&EchoServer::onConnection,this,std::placeholders::_1));
        // 对于可读写消息,绑定EchoServer::onMessage()
        server_.setMessageCallback(
            bind(&EchoServer::onMessage,this,
                std::placeholders::_1,std::placeholders::_2,std::placeholders::_3));
        // 设置合适的线程数量
        server_.setThreadNum(3); // 启动3个工作线程(3个subLoop)
    }
    // 启动服务器:调用底层TcpServer::start()
    void start(){
        server_.start();
    }
private:
    // 连接建立或者断开的回调
    void onConnection(const TcpConnectionPtr &conn){
        // 如果是连接已建立,则输出一条日志
        if(conn->connected()){
            LOG_INFO("Connection UP: %s",conn->peerAddr().toIpPort().c_str());
        }
        // 如果是连接已断开,输出日志
        else{
            LOG_INFO("Connection DOWN: %s",conn->peerAddr().toIpPort().c_str());
        }
    }
    // 可读写事件回调
    void onMessage(const TcpConnectionPtr& conn,Buffer* buf,Timestamp time){
        string msg=buf->retrieveAllString(); // 提取全部数据
        LOG_INFO("recv: %s",msg.c_str());
        conn->send(msg); // 原样发回
        conn->shutDown(); // 关闭写端 EPOLLHUP => closeCallback_()
    }
private:
    EventLoop *loop_;
    TcpServer server_;
};

int main(){
    EventLoop loop; // mainLoop
    InetAddress addr(8000,"192.168.76.128"); // 127.0.0.1 8000
    EchoServer server(&loop,addr,"EchoServer-01");
    server.start();
    loop.loop(); // 启动mainLoop的底层Poller
    return 0;
}