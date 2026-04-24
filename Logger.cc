#include <iostream>
#include "Logger.h"
#include "Timestamp.h"

using std::cout;
using std::endl;
using std::cerr;
using std::cin;

// 返回唯一的日志实例
Logger& Logger::instance(){
    static Logger logger;
    return logger;
}

// 设置日志级别
void Logger::setLogLevel(int level){
    logLevel_=level;
}

// 写日志 [级别] time : msg 
void Logger::log(string msg){
    switch(logLevel_){
        case INFO:
            cout<<"[INFO]";
            break;
        case ERROR:
            cout<<"[ERROR]";
            break;
        case FATAL:
            cout<<"[FATAL]";
            break;
        case DEBUG:
            cout<<"[DEBUG]";
            break;
        default:break;
    }
    // 打印时间和msg
    cout<<Timestamp::now().toString()<<" : "<<msg<<endl;
}