#include "stream.h"


namespace sylar{


// 读取固定长度的数据
int Stream::readFixSize(void* buffer, size_t length){
    size_t offset = 0;
    int64_t left = length;
    // 循环读取，把length长度的数据全部读出来
    while(left > 0){
        // 调用 this->read()，利用多态性进行读取
        int64_t len = read((char*)buffer + offset, left);
        if(len <= 0){
            return len;
        }
        offset += len;
        left -= len;
    }
    return length;
}

int Stream::readFixSize(ByteArray::ptr ba, size_t length){
    int64_t left = length;
    // 循环读取，把length长度的数据全部读出来
    while(left > 0){
        // 调用 this->read()，利用多态性进行读取
        int64_t len = read(ba, left);
        if(len <= 0){
            return len;
        }
        left -= len;
    }
    return length;
}

// 写入固定长度的数据
int Stream::writeFixSize(void* buffer, size_t length){
    size_t offset = 0;
    int64_t left = length;
    // 循环写入
    while(left > 0){
        // 调用 this->write()，利用多态性写入
        int64_t len = write((char*)buffer + offset, left);
        if(len <= 0){
            return len;
        }
        offset += len;
        left -= len;
    }
    return length;
}

int Stream::writeFixSize(ByteArray::ptr ba, size_t length){
    int64_t left = length;
    // 循环写入，把length长度的数据全部读出来
    while(left > 0){
        // 调用 this->write()，利用多态性写入
        int64_t len = write(ba, left);
        if(len <= 0){
            return len;
        }
        left -= len;
    }
    return length;
}


}