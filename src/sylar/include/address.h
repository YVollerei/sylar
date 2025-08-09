#pragma once

#include <iostream>
#include <memory>
#include <vector>
#include <string>
#include <map>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/un.h>
#include <arpa/inet.h>
#include <unistd.h>


namespace sylar{

class IPAddress;

class Address{
public:
    using ptr = std::shared_ptr<Address>;

    virtual ~Address(){}

    // 返回协议族
    int getFamily() const;

    // 根据地址族信息返回一个包含子类信息的基类指针
    static Address::ptr Create(const sockaddr* addr, socklen_t addrlen);

    // 通过host地址返回对应条件的所有Address
    // result: 保存满足条件的Address
    // host: 域名,服务器名等.举例: www.sylar.top[:80] (方括号为可选内容)
    // family: 协议族(AF_INT, AF_INT6, AF_UNIX)
    // type: socketl类型SOCK_STREAM、SOCK_DGRAM 等
    // protocol: 协议,IPPROTO_TCP、IPPROTO_UDP 等
    static bool Lookup(std::vector<Address::ptr> &result, const std::string &host,
                       int family = AF_INET, int type = 0, int protocol = 0);

    // 通过host地址返回对应条件的任意Address
    static Address::ptr LookupAny(const std::string &host,
                                  int family = AF_INET, int type = 0, int protocol = 0);

    // 通过host地址返回对应条件的任意IPAddress
    static std::shared_ptr<IPAddress> LookupAnyIPAddress(const std::string &host,
                                                         int family = AF_INET, int type = 0, int protocol = 0);


    // 返回本机所有网卡的<网卡名, 地址, 子网掩码位数>
    //  map中 key=网卡名，value=<地址，子网掩码位数>
    // result 保存本机所有地址
    // family: 协议族(AF_INT, AF_INT6, AF_UNIX)
    static bool GetInterfaceAddresses(std::multimap<std::string, std::pair<Address::ptr, uint32_t>> &result,
                                      int family = AF_INET);

    // 获取指定网卡的地址和子网掩码位数
    // result: 保存指定网卡所有地址
    // iface: 网卡名称
    static bool GetInterfaceAddresses(std::vector<std::pair<Address::ptr, uint32_t>> &result, const std::string &iface, int family = AF_INET);

    // 返回sockaddr指针，只读
    virtual const sockaddr* getAddr() const = 0;

    // 返回sockaddr指针，读写
    virtual sockaddr* getAddr() = 0;

    // 返回sockaddr的长度
    virtual socklen_t getAddrLen() const = 0;

    // 输出可读性地址到流
    virtual std::ostream& insert(std::ostream& os) const = 0;

    // 返回可读性地址的字符串
    std::string toString() const;

    // 重载关系运算符
    bool operator<(const Address& rhs) const;

    bool operator==(const Address& rhs) const;

    bool operator!=(const Address& rhs) const;
};

class IPAddress: public Address{
public:
    using ptr = std::shared_ptr<IPAddress>;

    // 域名转换为一个IP地址
    static IPAddress::ptr Create(const char* address, uint16_t port);

    // 获取广播地址
    // prefix_len: 子网掩码位数
    virtual IPAddress::ptr broadcastAddress(uint32_t prefix_len) = 0;

    // 获取网段
    virtual IPAddress::ptr networkAddress(uint32_t prefix_len) = 0;

    // 获取子网掩码地址
    virtual IPAddress::ptr subnetMask(uint32_t prefix_len) = 0;

    // 返回端口号
    virtual uint32_t getPort() const = 0;

    // 设置端口号
    virtual void setPort(uint16_t v) = 0;
};

// IPv4地址类
class IPv4Address: public IPAddress{
public:
    using ptr = std::shared_ptr<IPv4Address>;

    // 构造函数
    IPv4Address(const sockaddr_in& address);

    IPv4Address(uint32_t address = INADDR_ANY, uint16_t port = 0);

    // 可读字符串转换为IPv4地址
    static IPv4Address::ptr Create(const char* address, uint16_t port);
    
    const sockaddr* getAddr() const override;
    sockaddr* getAddr() override;
    socklen_t getAddrLen() const override;
    std::ostream& insert(std::ostream &os) const override;

    IPAddress::ptr broadcastAddress(uint32_t prefix_len) override;
    IPAddress::ptr networkAddress(uint32_t prefix_len) override;
    IPAddress::ptr subnetMask(uint32_t prefix_len) override;
    uint32_t getPort() const override;
    void setPort(uint16_t v) override;
    
private:
    sockaddr_in m_addr;
};

// IPv6地址类
class IPv6Address: public IPAddress{
public:
    using ptr = std::shared_ptr<IPv6Address>;

    // 构造函数
    IPv6Address();

    IPv6Address(const sockaddr_in6& address);

    static IPv6Address::ptr Create(const char* address, uint16_t port);

    // IPv6地址格式：IPv6 地址是 128 位长，通常以 十六进制 表示，分为 8 组，每组 16 位（4 个十六进制字符），用冒号 (:) 分隔、
    // 所以一个IPv6地址可以使用16个十六进制字符表示
    IPv6Address(const uint8_t address[16], uint16_t port = 0);

    const sockaddr* getAddr() const override;
    sockaddr* getAddr() override;
    socklen_t getAddrLen() const override;
    std::ostream& insert(std::ostream &os) const override;

    IPAddress::ptr broadcastAddress(uint32_t prefix_len) override;
    IPAddress::ptr networkAddress(uint32_t prefix_len) override;
    IPAddress::ptr subnetMask(uint32_t prefix_len) override;
    uint32_t getPort() const override;
    void setPort(uint16_t v) override;
    
private:
    sockaddr_in6 m_addr;
};

// UnixSocket地址类
class UnixAddress: public Address{
public:
    using ptr = std::shared_ptr<UnixAddress>;

    // 构造函数
    UnixAddress();

    UnixAddress(const std::string& path);

    const sockaddr* getAddr() const override;
    sockaddr* getAddr() override;
    socklen_t getAddrLen() const override;
    void setAddrLen(uint32_t v);
    std::string getPath() const;
    std::ostream& insert(std::ostream &os) const override;
    
private:
    sockaddr_un m_addr;
    // m_length 表示当前 sockaddr_un 地址结构中有效内容的大小（一般为结构体中sun_path之前的长度 + sun_path长度）
    socklen_t m_length;
};

// 未知地址类
class UnknownAddress: public Address{
public:
    using ptr = std::shared_ptr<UnknownAddress>;

    // 构造函数
    UnknownAddress(int family);

    UnknownAddress(const sockaddr& addr);

    const sockaddr* getAddr() const override;
    sockaddr *getAddr() override;
    socklen_t getAddrLen() const override;
    std::ostream& insert(std::ostream &os) const override;
    
private:
    sockaddr m_addr;
};

std::ostream& operator<<(std::ostream& os, const Address& addr);

}

