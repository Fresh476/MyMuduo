#pragma once

/*
    noncopyable类删除了拷贝构造函数和赋值重载
    通过noncopyable类继承而来的类同样无法进行拷贝构造和赋值重载
    在代码量较大的工程项目中,设计noncopyable类可以更加优雅地将大量类的拷贝构造和赋值重载禁用
*/

class noncopyable{
public:
    noncopyable(const noncopyable&) = delete;
    noncopyable& operator=(const noncopyable&) = delete;
protected:
    /*
        noncopyable类的默认构造函数和默认析构函数设置为protected,
        这样使得从noncopyable继承而来的类可以正常构造和析构,
        但是类外无法访问noncopyable类,保证了封装特性
    */
    noncopyable() = default; 
    ~noncopyable() = default;
};