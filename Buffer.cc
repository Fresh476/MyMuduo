#include "Buffer.h"
#include <sys/uio.h>
#include <unistd.h>

/*
    传统的read()方法的局限性:只能一次性把读出的数据写入指定的缓冲区
    如果该缓冲区太小导致一次读不完,就要多次读,导致数据多次拷贝和多次系统调用
    如果该缓冲区太大,又会导致内存浪费

    故Muduo网络库使用堆缓冲区(buffer_)+临时栈缓冲区(char extrabuf[65536])结合的方式
    同时使用功能更强大的readv(int fd,const struct iovec* vec,int iovcnt)方法
    iovec是一个结构体,定义为 struct iovec{
        void *iov_base; // 缓冲区的首地址
        size_t iov_len; // 缓冲区的长度
    };
    readv()接收一个iovec对象数组,里面可以保存很多个用于保存读取数据的缓冲区,iovcnt即为缓冲区的个数
    调用readv()可以将数据依次保存到iovec对象数组指定的若干个缓冲区中,可以一次读取更多的数据,
    假如数据较短,可以直接读到堆缓冲区buffer_中,则iovcnt填入1,直接传入buffer_写缓冲区的地址
    假如数据很长,则先读到buffer_中,多出的部分读到临时栈缓冲区extrabuf中,同时iovcnt填入2
    待所有数据读取完毕,再把临时栈缓冲区的数据写入buffer_,并更改写指针的位置
    这样就保证了内存的高利用率和读取操作的高效性
*/

/*
    retrieve():读取len字节的数据后,调整读写指针的位置
    如果已读取的字节数小于可读数据的总长度,说明未读完,读指针后移len个位置,下次从这里开始读
    如果已经读出了全部可读数据,则把读写指针恢复原位
*/
void Buffer::retrieve(size_t len){
        // 如果已读取的字节数小于可读数据的总长度,说明未读完,则读指针后移len个位置
        if(len<readableBytes()){
            readerIndex_+=len;
        }
        // 如果已经读出了全部可读数据,则将读写指针恢复原位
        else{
            retrieveAll();
        }
}

/*
    retrieveAsString():从可读区提取长度为len的字符串返回,同时调整读写指针的位置
*/
string Buffer::retrieveAsString(size_t len){
        string result(peek(),len);
        retrieve(len);
        return result;
}

/*
    ensureWtiteableBytes():检验可写区能否写入长度为len的字符串,若不够则扩容
*/
void Buffer::ensureWriteableBytes(size_t len){
    if(writeableBytes()<len){
        makeSpace(len);
    }
}

/*
    makeSpace():给buffer_扩容len个字节,需要判断真溢出/假溢出
    可读区可能只读了一部分,导致头部与读指针之前出现空白区域,头部+空白总共长度为prependableBytes()
    验证可写区域总长度是否真的小于要写入的长度,若是则必须扩容len个字节(真溢出)
    如果当前可写长度小于len,但读指针与头部存在足够大的空闲区域,可以通过前移数据的方式写入(假溢出)
*/
// 给buffer_扩容len个字节
void Buffer::makeSpace(size_t len){
    // 注意writeableBytes()+prependableBytes()是可写长度+头部长度,故右侧也要算上头部长度
    if(writeableBytes()+prependableBytes()<len+kCheapPrepend){
        buffer_.resize(writerIndex_+len);
    }
    else{
        size_t readble=readableBytes(); // 记录未读取数据的长度
        // 把可读区[readerIndex_,writerIndex_)的数据前移,将其首地址移动到kCheapPrepend的位置
        copy(begin()+readerIndex_,begin()+writerIndex_,begin()+kCheapPrepend);
        readerIndex_=kCheapPrepend; // 读指针复位
        writerIndex_=readerIndex_+readble; // 写指针前移
    }
} 

/*
    append():核心API,把长度为len的数据data写入可写区
    先确保有足够大的空间,然后把指定长度的数据复制到可写区,最后移动写指针
*/
void Buffer::append(const char *data,size_t len){
    ensureWriteableBytes(len);
    copy(data,data+len,beginWrite());
    writerIndex_+=len; 
}

/*
    readFd():核心API,从fd上读取数据保存到接收缓冲区
    使用系统调用readv(),采取堆内存(buffer_)+临时栈内存(char extrabuf[65536])的方式尽可能多地读取数据
    如果堆缓冲区可写长度很大,则只使用堆内存,否则先保存到堆内存,余下数据保存到临时栈内存
    然后若栈内存确实保存了信息,则追加到buffer_中;同时处理出错信息
*/
ssize_t Buffer::readFd(int fd,int *saveErrno){
    char extrabuf[65536]={0}; // 足够大的临时栈缓冲区
    struct iovec vec[2]; // 预先设置两个缓冲区对象
    const size_t writeable=writeableBytes(); // 先计算出可写区域的长度
    // 第一块缓冲区:使用buffer_堆缓冲区
    vec[0].iov_base=beginWrite();
    vec[0].iov_len=writeable;
    // 第二块缓冲区:使用extrabuf临时栈缓冲区
    vec[1].iov_base=extrabuf;
    vec[1].iov_len=sizeof(extrabuf);
    // 如果堆缓冲区可写长度小于临时栈缓冲区的长度,则使用这两个缓冲区,否则只使用堆缓冲区
    const int iovcnt=(writeable<sizeof(extrabuf))?2:1;
    const ssize_t n=::readv(fd,vec,iovcnt);
    
    if(n<0){
        *saveErrno=errno;
    }
    // 如果写入的数据长度小于可写区域的长度,说明栈缓冲区实际上未使用
    else if(n<=writeable){
        writerIndex_+=n; // 直接更新写指针位置即可
    }
    // 如果写入的数据长度大于可写区域的长度,说明栈缓冲区被写入了n-writeable个字节
    else{
        writerIndex_=buffer_.size(); // 写指针移动到末尾
        append(extrabuf,n-writeable); // 栈缓冲区的数据追加到buffer_中(包括扩容+移动写指针)
    }
    return n;
}

/*
    writeFd():核心API,把缓冲区的数据发送给指定的fd
    直接通过系统调用write()把可写区的全部数据发送给fd即可
*/
ssize_t Buffer::writeFd(int fd,int *saveErrno){
    ssize_t n=::write(fd,peek(),readableBytes());
    if(n<0){
        *saveErrno=errno;
    }
    return n;
}