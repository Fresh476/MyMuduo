#pragma once

#include <unistd.h>
#include <sys/syscall.h>

/*
    CurrentThread封装了当前线程的id并缓存,避免每次都通过系统调用获取,提高了效率
    __thread是线程局部存储的关键字,使得每个线程存储的tid值都是不同的
    使用__builtin_except进行分支预测以提高效率,__builtin_except(条件,期望值)
    builtin_expect(t_cachedTid==0,0)表示t_cachedTid==0的情况很少发生,CPU可以预取其不为0的分支指令
*/
namespace CurrentThread{
    extern __thread int t_cachedTid; // 缓存当前线程的id,初始化为0
    void cacheTid(); // 获取当前线程的id
    inline int tid(){
        // 如果还没有获取过当前线程的id,则获取一下
        if(__builtin_expect(t_cachedTid==0,0)){
            cacheTid();
        }
        // 如果之前已经获取过,则直接返回
        return t_cachedTid;
    }
};