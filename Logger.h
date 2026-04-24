#pragma once

#include <string>
#include "noncopyable.h"

using std::string;

// 编写4个宏函数作为用户接口,写入各种级别的日志
#define LOG_INFO(logmsgFormat,...) \
    do \
    { \
        Logger &logger=Logger::instance(); \
        logger.setLogLevel(INFO); \
        char buf[1024]={0}; \
        snprintf(buf,1024,logmsgFormat,##__VA_ARGS__); \
        logger.log(buf); \
    }while(0)

#define LOG_ERROR(logmsgFormat,...) \
    do \
    { \
        Logger &logger=Logger::instance(); \
        logger.setLogLevel(ERROR); \
        char buf[1024]={0}; \
        snprintf(buf,1024,logmsgFormat,##__VA_ARGS__); \
        logger.log(buf); \
    }while(0)

#define LOG_FATAL(logmsgFormat,...) \
    do \
    { \
        Logger& logger=Logger::instance(); \
        logger.setLogLevel(FATAL); \
        char buf[1024]={0}; \
        snprintf(buf,1024,logmsgFormat,##__VA_ARGS__); \
        logger.log(buf); \
        exit(-1); \
    }while(0)

#ifdef MUDEBUG
#define LOG_DEBUG(logmsgFormat,...) \
    do \
    { \
        Logger& logger=Logger::instance(); \
        logger.setLogLevel(DEBUG); \
        char buf[1024]={0}; \
        snprintf(buf,1024,logmsgFormat,##__VA_ARGS__); \
        logger.log(buf); \
    }while(0)
#else
#define LOG_DEBUG(logmsgFormat,...) 
#endif

/*
定义日志的级别:
    1.INFO: 正常的流程记录
    2.ERROR: 出错信息,但程序仍可正常运行
    3.FATAL: 严重的错误信息,强制退出
    4.DEBUG: 调试信息
*/
enum LogLevel{
    INFO,
    ERROR,
    FATAL,
    DEBUG,
};

// 输出一个日志类(单例模式)
class Logger: noncopyable{
public:
    // 获取日志的唯一实例对象
    static Logger& instance();
    // 设置日志级别
    void setLogLevel(int level);
    // 写日志
    void log(string msg);
private:
    Logger(){};
private:
    int logLevel_;
};

