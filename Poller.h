#pragma once
/*
    muduo网络库中多路事件分发器的核心IO复用模块
    Poller是一个抽象基类,封装了操作系统提供的IO多路复用机制(epoll/poll)
    需要在Poller的基础上继承出PollPoller类或EpollPoller类
    PollPoller类即封装poll机制,EPollPoller类即封装epoll机制,本网络库只实现epoll机制
    Poller的核心作用是把发生的事件组装成Channel列表返回,epoll的部分由子类EPollPoller实现
*/

#include <vector>
#include <unordered_map>
#include "noncopyable.h"
#include "Timestamp.h"

using std::vector;
using std::unordered_map;

class Channel;
class EventLoop;

/*
    Poller的主要成员为:
    1.ownerLoop_:所属的EventLoop,一个EventLoop管理多个Channel和一个Poller,且这些Channel都注册到这个Poller上
    2.channels_:Channel列表,存储所有注册在当前Poller上的Channel
    以键值对map的形式存储,当前Channel的fd作为键,当前Channel的地址作为值
    
    Poller的主要成员方法为:
    1.构造函数:通过外部传入的EventLoop对象的地址构造Poller对象
    2.poll():纯虚函数,在子类EPollPoller中重写,封装epoll_wait()监听发生的事件
    3.updateChannel()/removeChannel():纯虚函数,在子类EPollPoller中重写,将传入的Channel从Poller中更新/删除
    4.bool hasChannel():辅助函数,判断传入的Channel是否已经加入到Poller中
    5.Poller* newDefaultPoller():调用此接口产生对应的子类对象,用父类指针的形式返回
*/
class Poller : noncopyable {
public:
    using ChannelList=vector<Channel*>;

    Poller(EventLoop* loop);
    virtual ~Poller()=default;

    // 给所有IO复用保留统一的接口,由子类重写,多态调用
    virtual Timestamp poll(int timeoutMs,ChannelList *activeChannels)=0;
    virtual void updateChannel(Channel *channel)=0;
    virtual void removeChannel(Channel* channel)=0;

    bool hasChannel(Channel* channel)const;
    static Poller* newDefaultPoller(EventLoop *loop);
protected:
    using ChannelMap=unordered_map<int,Channel*>; // <fd,Channel*>
    ChannelMap channels_; // 注册到当前Poller中的所有Channel(核心成员)
private:
private:
    EventLoop *ownerLoop_; // Poller所属的事件循环
};