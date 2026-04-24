#include "CurrentThread.h"

namespace CurrentThread{
    __thread int t_cachedTid=0;
    void cacheTid(){
        // 如果之前还没有获取过当前线程的tid,则通过系统调用获取,保存在t_cachedTid中
        if(t_cachedTid==0){
            t_cachedTid=static_cast<pid_t>(::syscall(SYS_gettid));
        }
    }
};
