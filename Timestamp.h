#pragma once

#include <iostream>
#include <string>
#include "noncopyable.h"

using std::string;

/*
    Timestamp:时间戳类,用于实现基于时间戳的任务调度、定时器、超时处理等功能(待扩展)

    Timestamp的主要成员为:
    1.microSecondsSinceEpoch_:一个64位int,即调用time()获取的秒数(1970年至今经过的秒数)

    Timestamp的主要方法为:
    1.构造函数:可默认构造(无效时间戳),也可通过传入的秒数构造Timestamp对象
    2.now():静态方法,返回封装了当前时间段Timestamp对象
    3.toString():将底层存储的时间以字符串的形式返回,格式year/month/day hour:min:sec
*/
class Timestamp{
public:
    Timestamp();
    explicit Timestamp(int64_t microSecondsSinceEpoch);
    ~Timestamp() = default;

    static Timestamp now();
    string toString()const;
private:
    int64_t microSecondsSinceEpoch_;
};