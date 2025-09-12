#pragma once

#include <memory>
#include <string>
#include <iostream>
#include "address.h"
#include "noncopyable.h"

namespace sylar{

class Socket: public std::enable_shared_from_this<Socket>, public Noncopyable{
public:
    using ptr = std::shared_ptr<Socket>;
    using weak_ptr = std::weak_ptr<Socket>;

    enum Type{
        TCP = SOCK_STREAM,
        UDP = SOCK_DGRAM
    };

    enum Family{
        IPv4 = AF_INET,
        IPv6 = AF_INET6,
        Unix = AF_UNIX
    };

    // 创建TCP Socket（协议族同参数addr）
    static Socket::ptr CreateTCP(Address::ptr addr);

    // 创建UDP Socket（协议族同参数addr）
    static Socket::ptr CreateUDP(Address::ptr addr);

    // 创建IPv4的TCP Socket
    static Socket::ptr CreateTCPSocket();

    // 创建IPv6的TCP Socket
    static Socket::ptr CreateTCPSocket6();

    // 创建Unix的TCP Socket
    static Socket::ptr CreateUnixTCPSocket();

    // 创建IPv4的UDP Socket
    static Socket::ptr CreateUDPSocket();

    // 创建IPv6的UDP Socket
    static Socket::ptr CreateUDPSocket6();

    // 创建Unix的UDP Socket
    static Socket::ptr CreateUnixUDPSocket();

    // 构造函数
    Socket(int family, int type, int protocol = 0);

    // 析构函数
    ~Socket();

    // 获取发送超时时间
    int64_t getSendTimeout() const;
    // 设置发送超时时间
    void setSendTimout(int64_t v);

    // 获取接收超时时间
    int64_t getRecvTimeout() const;
    // 设置接收超时时间
    void setRecvTimeout(int64_t v);

    // 获取sockopt
    bool getOption(int level, int optname, void *result, socklen_t *optlen);
    // 获取sockopt（更易用的版本）
    template<typename T>
    bool getOption(int level, int optname, T& result){
        socklen_t len = sizeof(T);
        return getOption(level, optname, result, &len);
    }

    // 设置sockopt
    bool setOption(int level, int optname, const void *optval, socklen_t optlen);
    // 设置sockopt（更易用的版本）
    template<typename T>
    bool setOption(int level, int optname, const T& optval){
        return setOption(level, optname, &optval, sizeof(T));
    }

    // 封装accept，接收connect连接
    Socket::ptr accept();

    // 封装bind，绑定地址
    bool bind(const Address::ptr addr);

    // 封装connect，连接地址，可设置超时时间
    bool connect(const Address::ptr addr, uint64_t timeout_ms = -1);
    // 重新连接远端地址
    bool reconnect(uint64_t timeout_ms = -1);

    // 封装listen，监听socket
    // backlog：未完成连接队列的最大长度
    bool listen(int backlog = SOMAXCONN);

    // 封装close，关闭socket
    bool close();

    // send
    int send(const void *buf, size_t len, int flags = 0);
    int send(const iovec *buf, size_t len, int flags = 0);
    int sendTo(const void *buf, size_t len, const Address::ptr toAddr, int flags = 0);
    int sendTo(const iovec *buf, size_t len, const Address::ptr toAddr, int flags = 0);

    // recv
    int recv(void *buf, size_t len, int flags = 0);
    int recv(iovec *buf, size_t len, int flags = 0);
    int recvfrom(void *buf, size_t len, Address::ptr fromAddr, int flags = 0);
    int recvfrom(iovec *buf, size_t len, Address::ptr fromAddr, int flags = 0);

    // 获取远端地址
    Address::ptr getRemoteAddress();
    // 获取本地地址
    Address::ptr getLocalAddress();

    // 获取sockfd
    int getSocket() const { return m_sock; }
    // 获取协议族
    int getFamily() const { return m_family; }
    // 获取类型
    int getType() const { return m_type; }
    // 获取协议
    int getProtocal() const { return m_protocol; }
    // 返回是否连接
    bool isConnected() const { return m_isConnected; }

    // 返回当前socket是否有效
    bool isValid() const;

    // 返回socket错误
    int getError();

    // 输出信息到流中
    std::ostream& dump(std::ostream& os) const;
    std::string toString() const;

    // 取消读
    bool cancelRead();
    // 取消写
    bool cancelWrite();
    // 取消accept
    bool cancelAccept();
    // 取消所有事件
    bool cancelAll();

private:
    // 初始化socket
    void initSock();

    // 创建socket
    void newSock();

    // 接收一个int类型的sockfd来初始化自身
    bool init(int sock);

private:
    // sockfd
    int m_sock;
    // 协议族
    int m_family;
    // 类型（SOCK_STREAM、SOCK_DGRAM 等）
    int m_type;
    // 协议
    int m_protocol;
    // 是否连接
    bool m_isConnected;
    // 一个connect的本地地址
    Address::ptr m_localAddress;
    // 一个connect的远端地址
    Address::ptr m_remoteAddress;
};

std::ostream& operator<<(std::ostream& os, const Socket& sock);


}