#include "Poller.h"
#include "Channel.h"

/*
    Poller的构造函数:接收一个外部传入的EventLoop对象loop的地址
    将该loop绑定到底层的成员ownerLoop_上
*/
Poller::Poller(EventLoop *loop):ownerLoop_(loop){
}

/*
    判断传入的参数channel是否已经加入到当前Poller中
    通过map容器提供的查询方法,把channel->fd()作为键进行查询,返回结果
*/
bool Poller::hasChannel(Channel *channel)const{
    auto it=channels_.find(channel->fd());
    return it != channels_.end() && it->second==channel;
}