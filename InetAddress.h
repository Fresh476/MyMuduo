#pragma once

#include <arpa/inet.h>
#include <netinet/in.h>
#include <string>

using std::string;

/*
    InetAddress类:封装sockaddr_in对象

    InetAddress类的主要成员为:
    1.addr_:sockaddr_in类对象,包含协议族/ip地址/端口号等信息

    InetAddress类的主要方法为:
    1.构造函数:接收ip和port(含默认值)/接收sockaddr_in对象,构造InetAddress对象
    2.toIp()/toPort()/toIpPort():一组将addr_转换为ip/port/ip+port的get方法
    3.getSockAddr():返回底层封装的addr_的get方法
    4.setSockAddr():给底层封装的addr_赋值的set方法
*/
class InetAddress{
public:
    explicit InetAddress(uint16_t port=0,string ip="127.0.0.1");
    explicit InetAddress(const sockaddr_in &addr):addr_(addr){}

    string toIp()const;
    string toIpPort()const;
    uint16_t toPort()const;
    const sockaddr_in* getSockAddr()const{return &addr_;}

    void setSockAddr(const sockaddr_in &addr){addr_=addr;}
private:
    sockaddr_in addr_;
};