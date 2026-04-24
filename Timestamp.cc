#include "Timestamp.h"

/*
    构造函数:默认构造(无效时间戳)/根据传入的时间秒数构造
*/
Timestamp::Timestamp():microSecondsSinceEpoch_(0){
}

Timestamp::Timestamp(int64_t microSecondsSinceEpoch):
    microSecondsSinceEpoch_(microSecondsSinceEpoch){
}

/*
    now():返回用当前时间秒数构造的时间戳对象
*/
Timestamp Timestamp::now(){
    return Timestamp(time(nullptr));
}

/*
    toString():将底层封装的秒数转换为字符串的形式返回,格式 year/mon/day hour:min:sec
    实际上是对localtime()的封装
*/
string Timestamp::toString()const{
    char buf[128]={0};
    tm *tm_time=localtime(&microSecondsSinceEpoch_);
    snprintf(buf,128,"%4d/%02d/%02d %02d:%02d:%02d",
        tm_time->tm_year+1900,
        tm_time->tm_mon+1,
        tm_time->tm_mday,
        tm_time->tm_hour,
        tm_time->tm_min,
        tm_time->tm_sec);
    return buf;
}

