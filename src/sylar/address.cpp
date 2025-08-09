#include "address.h"
#include "log.h"
#include "_endian.h"
#include <sstream>
#include <netdb.h>
#include <cstring>
#include <ifaddrs.h>



static sylar::Logger::ptr g_logger = SYLAR_LOG_NAME("system");

namespace sylar{

// 统计1的位数
template<typename T>
static uint32_t CountBytes(T value){
    uint32_t result = 0;
    // 原理：value非空时必定有一个1，
    // value-1后二进制低位中必定会有一位1变为0（11->10、10->01）
    for(; value; value &= value - 1){
        ++result;
    }
    return result;
}

// -创建一个指定位数的掩码，（高位为0，低位为1）
// bits:表示创建掩码时忽略的高位数，即需要从最高位保留为 0 的比特数
// 结果：返回一个掩码值（T 类型的整数），该掩码的低位为 1，高位为 0
template<typename T>
static T CreateMask(uint32_t bits){
    return (1 << (sizeof(T) - bits)) - 1;
}


// Adress

// 返回协议族
int Address::getFamily() const {
    return getAddr()->sa_family;
}

// 返回可读性地址的字符串
std::string Address::toString() const {
    std::stringstream ss;
    insert(ss);
    return ss.str();
}

// 重载关系运算符
bool Address::operator<(const Address& rhs) const {
    // 先比较字节序，再比较长度
    socklen_t minlen = std::min(getAddrLen(), rhs.getAddrLen());
    int result = memcmp(getAddr(), rhs.getAddr(), minlen);
    if(result < 0){
        return true;
    } else if(result > 0){
        return false;
    } else if(getAddrLen() < rhs.getAddrLen()){
        return true;
    }
    return false;
}

bool Address::operator==(const Address& rhs) const {
    return (getAddrLen() == rhs.getAddrLen()) && (memcmp(getAddr(), rhs.getAddr(), getAddrLen()) == 0);
}

bool Address::operator!=(const Address& rhs) const {
    return !(*this == rhs);
}

// 通过host地址返回对应条件的所有Address
bool Address::Lookup(std::vector<Address::ptr> &result, const std::string &host, int family, int type, int protocol){
    // 调用getaddrinfo进行查询
    addrinfo hints, *results, *next;
    // hints设置查询条件
    hints.ai_addr = NULL;
    hints.ai_addrlen = 0;
    hints.ai_canonname = NULL;
    hints.ai_family = family;
    hints.ai_flags = 0;
    hints.ai_next = NULL;
    hints.ai_protocol = protocol;
    hints.ai_socktype = type;

    // node存放地址
    std::string node;
    // service存放服务（端口号、协议名等）
    const char* service = NULL;

    // 检查IPv6格式
    // ipv6的地址示例：http://[2001:0:3238:E1:0063::FEFB]:80
    if(!host.empty() && host[0] == '['){
        // memchr结果指向第一个"]"出现的位置
        const char* endipv6 = (const char*)memchr(host.c_str(), ']', host.size() - 1);
        if(endipv6){
            if(*(endipv6 + 1) == ':'){
                // 获取端口号（:后的部分）
                service = endipv6 + 2;
            }
            // 获取地址（[]内的部分）
            node = host.substr(1, endipv6 - host.c_str() - 1);      // 指针运算
        }
    }

    // 检查常规格式（IPv4）
    if(node.empty()){
        service = (const char*)memchr(host.c_str(), ':', host.size());
        if(service){
            // 检查host中是否只有一个:
            if(!memchr(service + 1, ':', host.c_str() + host.size() - 1 - service)){
                // 格式正常
                node = host.substr(0, service - host.c_str());
                ++service;
            }
        }
    }

    // 特殊格式，没有service
    if(node.empty()){
        node = host;
    }

    // 调用getaddrinfo
    int error = getaddrinfo(node.c_str(), service, &hints, &results);
    if(error){
        SYLAR_LOG_DEBUG(g_logger) << "Address::Lookup getaddress(" << host << ", "
                                  << family << ", " << type << ") err=" << error << " errstr="
                                  << gai_strerror(error);
        return false;
    }

    // 解析查询结果
    // 由于results需要保持下来之后freeaddrinfo，所以使用next遍历
    for(next = results; next; next = next->ai_next){
        result.push_back(Address::Create(next->ai_addr, next->ai_addrlen));
        // SYLAR_LOG_DEBUG(g_logger) << "family:" << next->ai_family << ", sock type:" << next->ai_socktype;
    }
    freeaddrinfo(results);
    return !result.empty();
}

// 通过host地址返回对应条件的任意Address
Address::ptr Address::LookupAny(const std::string &host, int family, int type, int protocol){
    std::vector<Address::ptr> result;
    if(Lookup(result, host, family, type, protocol)){
        return result[0];
    }
    return nullptr;
}

// 通过host地址返回对应条件的任意IPAddress
std::shared_ptr<IPAddress> Address::LookupAnyIPAddress(const std::string &host, int family, int type, int protocol){
    std::vector<Address::ptr> result;
    if(Lookup(result, host, family, type, protocol)){
        for(auto& i : result){
            IPAddress::ptr v = std::dynamic_pointer_cast<IPAddress>(i);
            if(v){
                return v;
            }
        }
    }
    return nullptr;
}


// 返回本机所有网卡的<网卡名, 地址, 子网掩码位数>
bool Address::GetInterfaceAddresses(std::multimap<std::string, std::pair<Address::ptr, uint32_t>> &result, int family){
    // 处理的流程类似Lookup
    // 调用getifaddrs获取网卡相关信息
    struct ifaddrs *results, *next;
    if(getifaddrs(&results) != 0){
        SYLAR_LOG_ERROR(g_logger) << "Address::GetInterfaceAddresses getifaddrs "
                                  << " err=" << errno << " errstr=" << strerror(errno);
        return false;
    }

    try{
        for(next = results; next; next = next->ifa_next){
            Address::ptr addr;
            uint32_t prefix_len = ~0u;
            if(family != AF_UNSPEC && next->ifa_addr->sa_family != family){
                // 协议族不符合要求
                continue;
            }
            // 根据协议族创建网卡地址对象
            switch(next->ifa_addr->sa_family){
            case AF_INET: {
                addr = Address::Create(next->ifa_addr, sizeof(sockaddr_in));
                uint32_t& netmask = ((sockaddr_in*)next->ifa_netmask)->sin_addr.s_addr;
                prefix_len = CountBytes(netmask);
            } break;
            case AF_INET6: {
                addr = Address::Create(next->ifa_addr, sizeof(sockaddr_in6));
                in6_addr& netmask = ((sockaddr_in6*)next->ifa_netmask)->sin6_addr;
                prefix_len = 0;
                for(int i = 0; i < 16; ++i){
                    prefix_len += CountBytes(netmask.s6_addr[i]);
                }
            } break;
            default:
                break;
            }

            if(addr){
                result.insert(std::make_pair(next->ifa_name, 
                                             std::make_pair(addr, prefix_len)));
            }
        }
    } catch(...){
        SYLAR_LOG_ERROR(g_logger) << "Address::GetInterfaceAddresses exception";
        freeifaddrs(results);
        return false;
    }
    freeifaddrs(results);
    return !result.empty();
}

// 获取指定网卡的地址和子网掩码位数
bool Address::GetInterfaceAddresses(std::vector<std::pair<Address::ptr, uint32_t>> &result, const std::string &iface, int family){
    if(!iface.empty() || iface == "*"){
        // 任意网卡
        if(family == AF_INET || family == AF_UNSPEC){
            result.push_back(std::make_pair(Address::ptr(new IPv4Address()), 0u));
        } else if(family == AF_INET6 || family == AF_UNSPEC) {
            result.push_back(std::make_pair(Address::ptr(new IPv4Address()), 0u));
        }
        return true;
    }

    std::multimap<std::string, std::pair<Address::ptr, uint32_t>> results;
    if(!GetInterfaceAddresses(results, family)){
        return false;
    }

    // equal_range返回匹配的区间
    auto its = results.equal_range(iface);
    for(; its.first != its.second; ++its.first){
        result.push_back(its.first->second);
    }
    return !result.empty();
}


// 根据地址族信息返回一个包含子类信息的基类指针
Address::ptr Address::Create(const sockaddr* addr, socklen_t addrlen){
    if(!addr){
        return nullptr;
    }

    // 根据地址族返回准确的IP地址类型
    Address::ptr result;
    switch(addr->sa_family){
    case AF_INET:
        result = std::make_shared<IPv4Address>(*(const sockaddr_in*)addr);
        break;
    case AF_INET6:
        result = std::make_shared<IPv6Address>(*(const sockaddr_in6*)addr);
        break;
    default:
        result = std::make_shared<UnknownAddress>(*addr);
        break;
    }
    return result;
}

// IPAddress
// 域名转换为一个IP地址
IPAddress::ptr IPAddress::Create(const char* address, uint16_t port){
    addrinfo hints, *results;
    memset(&hints, 0, sizeof(hints));

    hints.ai_family = AF_UNSPEC;        // IPv4或IPv6
    hints.ai_flags = AI_NUMERICHOST;    // 不进行名字解析

    // 调用getaddrinfo
    int error = getaddrinfo(address, NULL, &hints, &results);
    if(error){
        SYLAR_LOG_ERROR(g_logger) << "IPAddress::Create(" << address << ", "
                                  << port <<") error=" << error
                                  << "errno=" << strerror(errno);
        return nullptr;
    }

    // 调用Address的Create方法获取准确的IP地址类（需要dynamic_cast）
    try{
        IPAddress::ptr result = std::dynamic_pointer_cast<IPAddress>(
            Address::Create(results->ai_addr, results->ai_addrlen));
        if(result){
            result->setPort(port);
        }
        // 使用完getaddrinfo后需要调用freeaddrinfo释放
        freeaddrinfo(results);
        return result;
    } catch(...){
        freeaddrinfo(results);
        return nullptr;
    }
}

// IPv4
IPv4Address::IPv4Address(const sockaddr_in& address)
    : m_addr(address){
}

IPv4Address::IPv4Address(uint32_t address, uint16_t port){
    memset(&m_addr, 0, sizeof(m_addr));
    m_addr.sin_family = AF_INET;
    // 转为大端字节序（网络字节顺序采用大端排序方式）
    m_addr.sin_port = byteswapToBigEndian(port);
    m_addr.sin_addr.s_addr = byteswapToBigEndian(address);
}

// 可读字符串转换为IPv4地址
IPv4Address::ptr IPv4Address::Create(const char* address, uint16_t port){
    // 调用 inet_pton 将字符串转换为IPv4地址
    IPv4Address::ptr rt(new IPv4Address);
    rt->m_addr.sin_port = byteswapToBigEndian(port);
    int res = inet_pton(AF_INET, address, &rt->m_addr.sin_addr);
    if(res <= 0){
        SYLAR_LOG_ERROR(g_logger) << "IPv4Address::Create(" << address << ", "
                                  << port << ") rt=" << res << " errno=" << errno
                                  << " errstr=" << strerror(errno);
        return nullptr;
    }
    return rt;
}

const sockaddr* IPv4Address::getAddr() const {
    return (sockaddr*)&m_addr;
}

sockaddr* IPv4Address::getAddr(){
    return (sockaddr*)&m_addr;
}

socklen_t IPv4Address::getAddrLen() const {
    return sizeof(m_addr);
}

std::ostream& IPv4Address::insert(std::ostream &os) const {
    uint32_t addr = byteswapToBigEndian(m_addr.sin_addr.s_addr);
    // int转为ipv4地址
    //  -&0xff：屏蔽掉其他位，只保留最低 8 位
    os << ((addr >> 24) & 0xff) << "."
       << ((addr >> 16) & 0xff) << "."
       << ((addr >> 8) & 0xff) << "."
       << (addr & 0xff);
    // port
    os << ":" << byteswapToBigEndian(m_addr.sin_port);
    return os;
}

// 广播地址低位为全1（如192.168.255.255）
IPAddress::ptr IPv4Address::broadcastAddress(uint32_t prefix_len){
    if(prefix_len > 32){
        return nullptr;
    }

    sockaddr_in baddr(m_addr);
    // IPv4地址与掩码做位或操作，得到广播地址（低位全1）
    baddr.sin_addr.s_addr |= byteswapToBigEndian(CreateMask<uint32_t>(prefix_len));
    return std::make_shared<IPv4Address>(baddr);
}

// 网段为高位全1（如255.255.137.135）
IPAddress::ptr IPv4Address::networkAddress(uint32_t prefix_len){
    if(prefix_len > 32){
        return nullptr;
    }

    sockaddr_in naddr(m_addr);
    // IPv4地址与掩码取反做位与操作，得到网段地址（高位全1）
    naddr.sin_addr.s_addr &= byteswapToBigEndian(~CreateMask<uint32_t>(prefix_len));
    return std::make_shared<IPv4Address>(naddr);
}

// 子网掩码，高位全1低位全0（如255.255.0.0）
IPAddress::ptr IPv4Address::subnetMask(uint32_t prefix_len){
    sockaddr_in subnet;
    memset(&subnet, 0, sizeof(subnet));
    subnet.sin_family = AF_INET;
    subnet.sin_addr.s_addr = ~CreateMask<uint32_t>(prefix_len);
    return std::make_shared<IPv4Address>(subnet);
}

uint32_t IPv4Address::getPort() const {
    return byteswapToBigEndian(m_addr.sin_port);
}

void IPv4Address::setPort(uint16_t v){
    m_addr.sin_port = byteswapToBigEndian(v);
}


// IPv6
IPv6Address::IPv6Address(){
    memset(&m_addr, 0, sizeof(m_addr));
    m_addr.sin6_family = AF_INET6;
}

IPv6Address::IPv6Address(const sockaddr_in6& address)
    : m_addr(address){
}

IPv6Address::IPv6Address(const uint8_t address[16], uint16_t port){
    memset(&m_addr, 0, sizeof(m_addr));
    m_addr.sin6_family = AF_INET6;
    m_addr.sin6_port = byteswapToBigEndian(port);
    memcpy(&m_addr.sin6_addr.s6_addr, address, 16);
}

// 可读字符串转换为IPv6地址
IPv6Address::ptr IPv6Address::Create(const char* address, uint16_t port){
    // 调用 inet_pton 将字符串转换为IPv6地址
    IPv6Address::ptr rt(new IPv6Address);
    rt->m_addr.sin6_port = byteswapToBigEndian(port);
    int res = inet_pton(AF_INET6, address, &rt->m_addr.sin6_addr);
    if(rt <= 0){
        SYLAR_LOG_ERROR(g_logger) << "IPv6Address::Create(" << address << ", "
                                  << port << ") rt=" << res << " errno=" << errno
                                  << " errstr=" << strerror(errno);
        return nullptr;
    }
    return rt;
}

const sockaddr* IPv6Address::getAddr() const {
    return (sockaddr*)&m_addr;
}

sockaddr* IPv6Address::getAddr(){
    return (sockaddr*)&m_addr;
}

socklen_t IPv6Address::getAddrLen() const {
    return sizeof(m_addr);
}

std::ostream& IPv6Address::insert(std::ostream &os) const {
    os <<"[";
    // 地址转换为16位（2字节）的指针，这样可以将地址分为8组
    uint16_t* addr = (uint16_t*)m_addr.sin6_addr.s6_addr;
    // ::在地址中只能出现一次，否则会有歧义
    bool used_zeros = false;
    // 将8组地址传入流
    for(size_t i = 0; i < 8; ++i){
        if(addr[i] == 0 && !used_zeros){
            // 跳过全0（IPv6中，使用双冒号(::)表示连续的 0）
            continue;
        }
        if(i && addr[i - 1] == 0 && !used_zeros){
            os << ":";
            used_zeros = true;
        }
        if(i){
            os << ":";
        }
        // 该组地址传入流
        os << std::hex << (int)byteswapToBigEndian(addr[i]) << std::dec;
    }

    if(!used_zeros && addr[7] == 0){
        // 处理最后一组为全0的情况
        os << "::";
    }

    os << "]:" << byteswapToBigEndian(m_addr.sin6_port);
    return os;
}

IPAddress::ptr IPv6Address::broadcastAddress(uint32_t prefix_len){
    // 注意：s6_addr中，索引靠前的部分为IPv6地址的高位，索引靠后的为低位
    // 将一个IPv6地址分为三部分处理
    // 高位不变，仅对索引为[prefix_len / 8]那组地址施加掩码操作
    sockaddr_in6 baddr(m_addr);
    baddr.sin6_addr.s6_addr[prefix_len / 8] |= CreateMask<uint8_t>(prefix_len % 8);
    // 低位变为全1 
    for(int i = prefix_len / 8 + 1; i < 16; ++i){
        baddr.sin6_addr.s6_addr[i] = 0xff;
    }
    return std::make_shared<IPv6Address>(baddr);
}

IPAddress::ptr IPv6Address::networkAddress(uint32_t prefix_len){
    sockaddr_in6 naddr(m_addr);
    naddr.sin6_addr.s6_addr[prefix_len / 8] &= CreateMask<uint8_t>(prefix_len % 8);
    // 低位变为全0
    for(int i = prefix_len / 8 + 1; i < 16; ++i){
        naddr.sin6_addr.s6_addr[i] = 0x00;
    }
    return std::make_shared<IPv6Address>(naddr);
}

IPAddress::ptr IPv6Address::subnetMask(uint32_t prefix_len){
    sockaddr_in6 subnet;
    memset(&subnet, 0, sizeof(subnet));
    subnet.sin6_family = AF_INET6;
    subnet.sin6_addr.s6_addr[prefix_len / 8] = ~CreateMask<uint8_t>(prefix_len % 8);
    for(uint32_t i = 0; i < prefix_len / 8; ++i){
        // 高位全1
        subnet.sin6_addr.s6_addr[i] = 0xff;
    }
    return std::make_shared<IPv6Address>(subnet);
}

uint32_t IPv6Address::getPort() const {
    return byteswapToBigEndian(m_addr.sin6_port);
}

void IPv6Address::setPort(uint16_t v){
    m_addr.sin6_port = byteswapToBigEndian(v);
}


// Unix

// 最大路径长度 = sockaddr_un的成员sun_path的大小 - 1（除去字符串末尾'\0'）
static const size_t MAX_PATH_LEN = sizeof(((sockaddr_un*)0)->sun_path) - 1;

UnixAddress::UnixAddress(){
    memset(&m_addr, 0, sizeof(m_addr));
    m_addr.sun_family = AF_UNIX;
    // 计算整个结构体的最大长度，offsetof保证移植性
    m_length = offsetof(sockaddr_un, sun_path) + MAX_PATH_LEN;
}

UnixAddress::UnixAddress(const std::string& path){
    memset(&m_addr, 0, sizeof(m_addr));
    m_addr.sun_family = AF_UNIX;
    // 这里m_length先记录路径的长度，算上末尾'\0'
    m_length = path.size() + 1;

    if(!path.empty() && path[0] == '\0'){
        // 空字符串
        --m_length;
    }

    if(m_length > sizeof(m_addr.sun_path)){
        // 路径长度超出范围
        throw std::logic_error("path too long");
    }
    memcpy(m_addr.sun_path, path.c_str(), m_length);
    // 完善m_length
    m_length += offsetof(sockaddr_un, sun_path);
}


const sockaddr* UnixAddress::getAddr() const {
    return (sockaddr*)&m_addr;
}

sockaddr* UnixAddress::getAddr(){
    return (sockaddr*)&m_addr;
}

void UnixAddress::setAddrLen(uint32_t v){
    m_length = v;
}


socklen_t UnixAddress::getAddrLen() const {
    return m_length;
}

std::string UnixAddress::getPath() const {
    std::stringstream ss;
    if(m_length > offsetof(sockaddr_un, sun_path) && m_addr.sun_path[0] == '\0'){
        // 处理特殊路径（路径以'\0'开头，非有效路径，可能为空路径）
        ss << "\\0" << std::string(m_addr.sun_path + 1, m_length - offsetof(sockaddr_un, sun_path) - 1);
    } else {
        ss << m_addr.sun_path;
    }
    return ss.str();
}

std::ostream& UnixAddress::insert(std::ostream &os) const {
    // 路径即为地址
    os << getPath();
    return os;
}


// UNKNON
UnknownAddress::UnknownAddress(int family){
    memset(&m_addr, 0, sizeof(m_addr));
    m_addr.sa_family = family;
}

UnknownAddress::UnknownAddress(const sockaddr& addr)
    : m_addr(addr){
}

const sockaddr* UnknownAddress::getAddr() const{
    return &m_addr;
}

sockaddr* UnknownAddress::getAddr(){
    return &m_addr;
}

socklen_t UnknownAddress::getAddrLen() const {
    return sizeof(m_addr);
}

std::ostream& UnknownAddress::insert(std::ostream &os) const {
    os << "[UnknownAddress family=" << m_addr.sa_family << "]";
    return os;
}


std::ostream& operator<<(std::ostream& os, const Address& addr){
    return addr.insert(os);
}


}