#pragma once

#include "socket.h"
#include "stream.h"


namespace sylar{

class SocketStream: public Stream{
public:
    // 构造函数
    SocketStream(Socket::ptr sock, bool ownner = true);

    // 析构函数，如果ownner==true，则对socket进行close
    ~SocketStream();

    // 读数据，除读取固定长度外，其余都声明为抽象函数
    virtual int read(void* buffer, size_t length) override;
    virtual int read(ByteArray::ptr ba, size_t length) override;

    // 写数据，除写入固定长度外，其余都声明为抽象函数
    virtual int write(void* buffer, size_t length) override;
    virtual int write(ByteArray::ptr ba, size_t length) override;

    // 关闭流
    virtual void close() override;

    // 返回socket
    Socket::ptr getSocket() const { return m_socket; } 

    // 返回是否连接
    bool isConnected() const;
protected:
    // Socket
    Socket::ptr m_socket;
    // 是否主控（将socket交给流全权管理）
    bool m_ownner;
};


}