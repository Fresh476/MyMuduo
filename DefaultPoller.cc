#include <stdlib.h>
#include "Poller.h"
#include "EPollPoller.h"

/*
    将newDefaultPoller()的实现单独放在一个文件中
    如果不这样做,只能在"Poller.cc"中实现该函数,且需要中途引入"EPollPoller.h"头文件
    在基类的.cc文件中引入派生类的.h文件是一种有缺陷的设计,应当尽量避免这样做
*/

/*
    newDefaultPoller():获取继承自Poller的poll/epoll实例
    由于本网络库只实现了epoll,故只能返回epoll的实例
*/
Poller* Poller::newDefaultPoller(EventLoop *loop){
    if(::getenv("MUDUO_USE_POLL")){
        return nullptr; 
    }
    else{
        return new EPollPoller(loop); 
    }
}