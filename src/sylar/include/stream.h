#pragma once

#include <memory>
#include "bytearray.h"


namespace sylar{

// 流结构
class Stream{
public:
    using ptr = std::shared_ptr<Stream>;

    // 虚析构函数
    virtual ~Stream(){}

    // 读写的结果可以使用内存指针接收，也可以使用ByteArray接收、

    // 读数据，除读取固定长度外，其余都声明为抽象函数
    virtual int read(void* buffer, size_t length) = 0;
    virtual int read(ByteArray::ptr ba, size_t length) = 0;
    virtual int readFixSize(void* buffer, size_t length);
    virtual int readFixSize(ByteArray::ptr ba, size_t length);

    // 写数据，除写入固定长度外，其余都声明为抽象函数
    virtual int write(void* buffer, size_t length) = 0;
    virtual int write(ByteArray::ptr ba, size_t length) = 0;
    virtual int writeFixSize(void* buffer, size_t length);
    virtual int writeFixSize(ByteArray::ptr ba, size_t length);

    // 兼容 const 缓冲区的便捷重载
    int writeFixSize(const void* buffer, size_t length){
        return writeFixSize(const_cast<void*>(buffer), length);
    }

    // 关闭流
    virtual void close() = 0;
};


}