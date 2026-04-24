#include <errno.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include "EPollPoller.h"
#include "Logger.h"
#include "Channel.h"

/*
    EPollPoller为Channel设置了三种状态:kNew(未添加)/kAdded(已添加)/kDeleted(已删除)
    恰好与Channel类中的三个静态常量成员相对应
*/
const int kNew=-1; 
const int kAdded=1; 
const int kDeleted=2; 

/*
    EPollPoller的构造函数:接收外部传入的EventLoop对象loop的地址
    将loop交给父类Poller初始化,使其与底层的ownerLoop_绑定
    同时调用epoll_create1()创建epollfd,将events_的初始大小设置为16
*/
EPollPoller::EPollPoller(EventLoop *loop): // 创建epollfd时禁止子进程继承该fd,传入EPOLL_CLOEXEC 
    Poller(loop),epollfd_(::epoll_create1(EPOLL_CLOEXEC)),
    events_(kInitEventListSize){
        if(epollfd_<0){ // 如果epoll创建失败,打印出错信息并退出
            LOG_FATAL("epoll_create error: %d\n",errno);
        }
}

/*
    EPollPoller的析构函数:EPollPoller负责底层epollfd的创建和删除
    故在析构函数中关闭epollfd
*/
EPollPoller::~EPollPoller(){
    ::close(epollfd_);
}

/*
    EPollPoller的核心方法:poll()方法,接收外部传入的ChannelList作为输出参数
    其调用epoll_wait(),阻塞监听所有注册在epoll上的文件描述符发生事件,并将发生的事件保存到events_中
    如果发生了事件,则根据返回值调用fillActiveChannels(),将所有活跃的Channel填入ActiveChannels
    同时根据已发生的事件的数量与events_的大小决定是否进行扩容操作
    若没有发生事件则打印超时信息,若出错则打印错误日志
*/
Timestamp EPollPoller::poll(int timeoutMs,ChannelList *activeChannels) {
    //LOG_INFO("func = %s, fd total count = %lu\n",__FUNCTION__,channels_.size());
    int numEvents=::epoll_wait(epollfd_,&(*events_.begin()),
        static_cast<int>(events_.size()),timeoutMs);
    int saveErrno=errno; // 保存当前errno的值,避免被其它线程或其它函数修改
    Timestamp now(Timestamp::now());

    if(numEvents>0){
        //LOG_INFO("%d events happened\n",numEvents);
        fillActiveChannels(numEvents,activeChannels);
        if(numEvents==events_.size()){
            events_.resize(events_.size()*2); 
        }
    }
    else if(numEvents==0){
        LOG_DEBUG("%s timeout!\n",__FUNCTION__);
    }
    else {
        if(saveErrno!=EINTR){
            errno=saveErrno;
            LOG_ERROR("EPollPoller::poll() error!\n");
        }
    }
    return now; // 返回发生事件的时间点
}

/*
    辅助私有方法fillActiveChannels():将发生的numEvents个事件填入输出参数activeChannels中
    遍历events_数组,根据其data.ptr字段获取活跃的Channel地址,根据其events字段获取发生的事件类型
    将这些信息组装成Channel,加入到activeChannels中
    最终这些Channel将被上层的EventLoop获取并处理
*/
void EPollPoller::fillActiveChannels(int numEvents,ChannelList *activeChannels)const {
    for(int i=0;i<numEvents;i++){
        Channel* channel=static_cast<Channel*>(events_[i].data.ptr);
        channel->set_revents(events_[i].events);
        activeChannels->push_back(channel);
    }
}

/*
    updateChannel()与removeChannel()方法:核心API,将参数Channel从EPollPoller中更新/删除

    updateChannel():
    首先获取当前Channel的状态(未添加/已添加/已删除)
    如果是新添加,则获取其fd并添加到容器channels_中,并将其标志位置为已添加,最后调用update()添加
    如果是已删除,则直接将其标志位置为已添加,调用update()添加即可
    如果是已添加,且其对任何事件都不感兴趣,则调用update()删除;否则调用update()修改

    removeChannel():
    获取当前Channel的fd,从容器channels_中删除
    再检验其状态,若已添加则调用update()从epoll树中删除
    最后将其状态修改为未添加

    函数调用链:
    channel->update()/remove() => 
    loop->updateChannel()/removeChannel() => 
    poller->updateChannel()/removeChannel()
*/
void EPollPoller::updateChannel(Channel* channel){
    //LOG_INFO("func = %s, fd = %d, events = %d, index = %d\n",
    //    __FUNCTION__,channel->fd(),channel->events(),channel->index());
    const int index=channel->index();
    if(index==kNew||index==kDeleted){
        if(index==kNew){
            int fd=channel->fd();
            channels_[fd]=channel;
        }
        channel->set_index(kAdded);
        update(EPOLL_CTL_ADD,channel);
    }
    else{
        int fd=channel->fd();
        if(channel->isNoneEvent()){
            update(EPOLL_CTL_DEL,channel);
            channel->set_index(kDeleted);
        }
        else{
            update(EPOLL_CTL_MOD,channel); 
        }
    }
}

void EPollPoller::removeChannel(Channel* channel){
    //LOG_INFO("func = %s, fd = %d\n",__FUNCTION__,channel->fd());
    int fd=channel->fd();
    channels_.erase(fd); 
    int index=channel->index(); 
    if(index==kAdded){ 
        update(EPOLL_CTL_DEL,channel);
    }
    channel->set_index(kNew); 
}

/*
    私有辅助函数update():根据传入的操作类型和Channel对象地址,在epoll树上进行添加/修改/删除操作
    其底层封装epoll_ctl(),并进行错误处理
*/
void EPollPoller::update(int operation,Channel *channel){
    int fd=channel->fd();
    epoll_event event;
    memset(&event,0,sizeof(event));
    event.events=channel->events();
    event.data.ptr=channel;
   
    if(::epoll_ctl(epollfd_,operation,fd,&event)<0){
        if(operation==EPOLL_CTL_DEL){
            LOG_ERROR("epoll_ctl del error: %d\n",errno);
        }
        else {
            LOG_FATAL("epoll_ctl add/mod fatal: %d\n",errno);
        }
    }
}

