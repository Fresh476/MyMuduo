#pragma once

#include <vector>
#include <sys/epoll.h>
#include "Poller.h"

using std::vector;

class Channel;

/*
    EPollPoller继承于父类Poller,重写父类的纯虚函数,并实现epoll的功能

    EPollPoller的主要成员为:
    1.epollfd_:调用epoll_creat1()获取,即epoll树的句柄,实现对epollfd的持有和管理
    2.events_:epoll_event类型的数组,存储所有在poll()中已发生的事件,是poll()方法的输出参数,
        其data.ptr字段存储Channel对象的地址,events字段存储发生的事件类型
    3.ownerLoop_(继承自父类Poller):所属的EventLoop
    4.channels_(继承自父类Poller):所有注册到当前EPollPoller上的Channel

    EPollPoller的主要成员方法为:
    1.构造函数:接收一个外部传入的EventLoop对象地址,构造当前EPollPoller对象
    2.析构函数:关闭底层的epollfd
    3.poll():重写父类的纯虚方法poll(),封装epoll_wait()监听并获取所有已发生的事件,组装成Channel并以列表形式返回
        由上层的EventLoop对象调用,EventLoop传入空的Channel列表,获取activeChannels并进行处理
    4.updateChannel()/removeChannel():重写父类的纯虚方法updateChannel()/removeChannel()
        先检验传入的Channel的状态,然后交给私有的update()方法处理
    5.update():私有方法,封装epoll_ctl,根据传入的operation,对Channel进行添加/更新/删除
    6.fillActiveChannels():私有方法,在事件发生后遍历所有的events_,获取对应的事件类型和Channel对象
        将其组装成ChannelList返回给调用者,在poll()中调用
*/
class EPollPoller: public Poller{
public:
    EPollPoller(EventLoop *loop);
    ~EPollPoller()override;
    
    // 重写基类Poller的抽象方法
    Timestamp poll(int timeoutMs,ChannelList *activeChannels)override; // 执行循环,核心API
    void updateChannel(Channel *channel)override; // add/mod(核心API)
    void removeChannel(Channel* channel)override; // del(核心API)
private:
    void fillActiveChannels(int numEvents,ChannelList *activeChannels)const;
    void update(int operation,Channel *channel); 
private:
    using EventList = vector<epoll_event>;
    int epollfd_; // 封装epoll树根节点(核心成员)
    EventList events_; // 已发生的事件集合(核心成员)
    static const int kInitEventListSize=16; // events_数组的初始大小
};