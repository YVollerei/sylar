#include "socket_stream.h"



namespace sylar{

// 构造函数
SocketStream::SocketStream(Socket::ptr sock, bool ownner)
    : m_socket(sock)
    , m_ownner(ownner){
}

// 析构函数，如果ownner==true，则对socket进行close
SocketStream::~SocketStream(){
    if(m_socket && m_ownner){
        m_socket->close();
    }
}

int SocketStream::read(void* buffer, size_t length){
    if(!isConnected()){
        // socket不处于连接姿态
        return -1;
    }
    // 调用Socket::recv
    return m_socket->recv(buffer, length);
}

int SocketStream::read(ByteArray::ptr ba, size_t length){
    if(!isConnected()){
        return -1;
    }
    std::vector<iovec> iovs;
    // 获取ByteArray的写缓存，读取到的数据写入ByteArray
    ba->getWriteBuffers(iovs, length);
    int rt = m_socket->recv(&iovs[0], length);
    if(rt > 0){
        // 更新m_position与m_size
        ba->setPosition(ba->getPosition() + rt);
    }
    return rt;
}

int SocketStream::write(void* buffer, size_t length){
    if(!isConnected()){
        return -1;
    }
    return m_socket->send(buffer, length);
}

int SocketStream::write(ByteArray::ptr ba, size_t length){
    if(!isConnected()){
        return -1;
    }
    std::vector<iovec> iovs;
    // 获取ByteArray的读缓存，写入的数据读入ByteArray
    ba->getReadBuffers(iovs, length);
    int rt = m_socket->send(&iovs[0], length);
    if(rt > 0){
        ba->setPosition(ba->getPosition() + rt);
    }
    return rt;
}

// 关闭流
void SocketStream::close() {
    if(m_socket){
        m_socket->close();
    }
}

// 返回是否连接
bool SocketStream::isConnected() const {
    return m_socket && m_socket->isConnected();
}

}