#pragma once

#include <sys/types.h>
#include <vector>
#include <algorithm>
#include <string>

using std::vector;
using std::string;
using std::copy;

/*
    Buffer缓冲区结构:
    -----------------------------------------------------------------
    |               |            |                                  |
    |               |            |                                  |
    |kCheapPrepend  | readable   |writable                          |
    |   bytes       |   bytes    |  bytes                           |
    |               |            |                                  |
    |-----------------------------------------------------------------
    0             readIndex    writeIndex                      buffer.size()
*/

/*
    Buffer类:用于实现发送缓冲区/接收缓冲区,TcpConnection类的核心组件
    为什么需要Buffer类?为了应对高并发网络通信中经常出现的问题:
    1.多条数据堆积在一起发送 => 粘包
    2.一条长数据被内核拆分成两次或多次发送 => 分包
    3.对端发来的数据一次接收不完
    4.本端发出的数据一次发送不完
    5.数据在发送/接收的过程中多次拷贝,效率低下

    Buffer类的设计思想:
    1.Buffer本身是一个预分配空间且可动态扩容的vector容器,存储字节流
    2.在该容器的头部划分出固定区域(8字节)存储数据的实际长度
    3.将容器分为可读区(已有有效数据)和可写区(空白内存),使用读写指针标记可读/可写区的起始位置
    4.扩容机制:首先判断真溢出还是假溢出,
        假溢出即虽然写指针移动到容器末尾,但是读指针前面有足够大的空白区域,此时把数据前移即可
        真溢出即不仅写指针移动到容器末尾,且读指针前已经没有足够的空白区域,此时对vector进行扩容

    Buffer类的主要成员为:
    1.buffer_:本质是vector<char>,按字节流存储的vector容器,预分配1024字节且可动态扩容
    2.readerIndex_:读指针,代表可读区域的起始下标
    3.writeIndex_:写指针,代表可写区域的起始下标

    Buffer类的主要方法为:
    1.构造函数:默认给buffer_分配8+1024字节的空间,读写指针均初始化为8字节处
    2.readableBytes()/writeableBytes():获取可读/可写区域的长度
    3.prependableBytes():获取头部所占字节数
    4.begin():返回buffer_的首地址(头部首地址)
    5.peek():返回可读区的首地址
    6.beginWrite():返回可写区的首地址
    7.retrive()/retriveAll():复位方法,读取数据后调整读写指针的位置
    8.retriveAllString()/retriveAsString():从可读区提取指定长度的字符串返回
    9.makeSpace():扩容方法,先验证真溢出还是假溢出
    10.ensureWriteableBytes():确保缓冲区有足够大的空间用于写入信息,不够则扩容
    11.append():把指定的数据写入到可写区
    12.readFd()/writeFd():核心API,向指定的fd上读取/发送数据
*/
class Buffer{
public:
    static const size_t kCheapPrepend=8; // 预留8字节空间记录数据的长度
    static const size_t kInitSize=1024; // 预分配缓冲区的初始长度

    // 构造函数:禁止隐式构造,传入预分配的缓冲区的初始长度,默认1024字节
    explicit Buffer(size_t initialSize=kInitSize):
        buffer_(kCheapPrepend+initialSize),
        readerIndex_(kCheapPrepend),writerIndex_(kCheapPrepend){
    }
    ~Buffer(){}

    size_t readableBytes()const {return writerIndex_-readerIndex_;} // 可读长度
    size_t writeableBytes()const {return buffer_.size()-writerIndex_;} // 可写长度
    size_t prependableBytes()const {return readerIndex_;} // 头部长度
    const char* peek()const{return begin()+readerIndex_;} //可读区首地址
    char *beginWrite(){return begin()+writerIndex_;} // 可写区首地址
    const char* beginWrite()const {return begin()+writerIndex_;} // 可写区首地址(常方法)

    void retrieve(size_t len); // 读取len个字节后,调整可读指针readerIndex_的位置
    void retrieveAll() {readerIndex_=writerIndex_=kCheapPrepend;} // 读写指针全部复位

    string retrieveAllString() {return retrieveAsString(readableBytes());} // 获取可读区字符串
    string retrieveAsString(size_t len); // 从可读区提取长度为len的字符串
    
    void ensureWriteableBytes(size_t len); // 确保可写入长度为len的数据
    void append(const char *data,size_t len); // 把长度为len的数据data写入可写区(核心API)
    
    ssize_t readFd(int fd,int *saveErrno); // 从fd上读取数据(核心API)
    ssize_t writeFd(int fd,int *saveErrno); // 通过fd发送数据(核心API)
private:
    char *begin() {return &*buffer_.begin();} // 返回buffer_首地址
    const char *begin()const {return &*buffer_.begin();} // 返回buffer_首地址(常方法)
    void makeSpace(size_t len); // 给buffer_扩充len个字节
private:
    vector<char> buffer_; // 封装底层要读写的字节流
    size_t readerIndex_; // 读起始位置
    size_t writerIndex_; // 写起始位置
};