#include "socket.h"
#include "log.h"
#include "fd_manager.h"
#include "macro.h"
#include "hook.h"
#include "iomanager.h"
#include <sys/socket.h>
#include <sys/types.h>
#include <netinet/tcp.h>


static sylar::Logger::ptr g_logger = SYLAR_LOG_NAME("system");

namespace sylar{

// 创建TCP Socket
Socket::ptr Socket::CreateTCP(Address::ptr addr){
    Socket::ptr sock(new Socket(addr->getFamily(), TCP, 0));
    return sock;
}

// 创建UDP Socket
Socket::ptr Socket::CreateUDP(Address::ptr addr){
    Socket::ptr sock(new Socket(addr->getFamily(), UDP, 0));
    sock->newSock();
    // UDP是无连接的
    sock->m_isConnected = true;
    return sock;
}

// 创建IPv4的TCP Socket
Socket::ptr Socket::CreateTCPSocket(){
    Socket::ptr sock(new Socket(IPv4, TCP, 0));
    return sock;
}

// 创建IPv6的TCP Socket
Socket::ptr Socket::CreateTCPSocket6(){
    Socket::ptr sock(new Socket(IPv6, TCP, 0));
    return sock;   
}

// 创建Unix的TCP Socket
Socket::ptr Socket::CreateUnixTCPSocket(){
    Socket::ptr sock(new Socket(Unix, TCP, 0));
    return sock;
}

// 创建IPv4的UDP Socket
Socket::ptr Socket::CreateUDPSocket(){
    Socket::ptr sock(new Socket(IPv4, UDP, 0));
    sock->newSock();
    sock->m_isConnected = true;
    return sock;
}

// 创建IPv6的UDP Socket
Socket::ptr Socket::CreateUDPSocket6(){
    Socket::ptr sock(new Socket(IPv6, UDP, 0));
    sock->newSock();
    sock->m_isConnected = true;
    return sock;
}

// 创建Unix的UDP Socket
Socket::ptr Socket::CreateUnixUDPSocket(){
    Socket::ptr sock(new Socket(Unix, UDP, 0));
    return sock;
}


// 构造函数
Socket::Socket(int family, int type, int protocol)
    : m_sock(-1)
    , m_family(family)
    , m_type(type)
    , m_protocol(protocol)
    , m_isConnected(false){   
}

// 析构函数
Socket::~Socket(){
    close();
}

// 获取发送超时时间
int64_t Socket::getSendTimeout() const{
    FdCtx::ptr ctx = FdMgr::GetInstance()->get(m_sock);
    if(ctx){
        return ctx->getTimeout(SO_SNDTIMEO);
    }
    return -1;
}

// 设置发送超时时间
void Socket::setSendTimout(int64_t v){
    struct timeval tv{ int(v / 1000), int(v % 1000 * 1000) };
    setOption(SOL_SOCKET, SO_SNDTIMEO, tv);
}

// 获取接收超时时间
int64_t Socket::getRecvTimeout() const{
    FdCtx::ptr ctx = FdMgr::GetInstance()->get(m_sock);
    if(ctx){
        return ctx->getTimeout(SO_RCVTIMEO);
    }
    return -1;    
}

// 设置接收超时时间
void Socket::setRecvTimeout(int64_t v){
    struct timeval tv{ int(v / 1000), int(v % 1000 * 1000) };
    setOption(SOL_SOCKET, SO_RCVTIMEO, tv);    
}

// 获取sockopt
bool Socket::getOption(int level, int optname, void *result, socklen_t *optlen){
    int rt = getsockopt(m_sock, level, optname, result, (socklen_t*)optlen);
    if(rt){
        SYLAR_LOG_ERROR(g_logger) << "getOption sock=" << m_sock 
                                  << " level=" << level << "option=" << optname
                                  << " errno=" << errno << " errstr=" << strerror(errno);
        return false;
    }
    return true;
}

// 设置sockopt
bool Socket::setOption(int level, int optname, const void *optval, socklen_t optlen){
    int rt = setsockopt(m_sock, level, optname, optval, optlen);
    if(rt){
        SYLAR_LOG_DEBUG(g_logger) << "setOption sock=" << m_sock 
                                  << " level=" << level << " option=" << optname
                                  << " errno=" << errno << " errstr=" << strerror(errno);
        return false;
    }
    return true;
}

// 封装accept，接收connect连接
Socket::ptr Socket::accept(){
    // sock用于存放连接发起方的socket（即远端socket）
    Socket::ptr sock(new Socket(m_family, m_type, m_protocol));
    int newsock = ::accept(m_sock, nullptr, nullptr);
    if(newsock == -1){
        SYLAR_LOG_ERROR(g_logger) << "accept(" << m_sock << ") errno="
                                  << errno << " errstr=" << strerror(errno);
        return nullptr;
    }
    // 调用init初始化sock
    if(sock->init(newsock)){
        return sock;
    }
    return nullptr;
}

// 封装bind，将一个地址绑定到socket上
bool Socket::bind(const Address::ptr addr){
    // 封装bind操作：检查socket - 调用bind
    m_localAddress = addr;
    // 检查socket
    if(!isValid()){
        // 如果当前socket无效，就创建一个新的socket
        newSock();
        if(SYLAR_UNLIKELY(!isValid())){
            return false;
        }
    }
    // 检查family
    if(SYLAR_UNLIKELY(addr->getFamily() != m_family)){
        SYLAR_LOG_ERROR(g_logger) << "bind sock.family("
                                  << m_family << ") addr.family(" << addr->getFamily()
                                  << ") not equal, addr=" << addr->toString();
        return false;
    }

    // 调用bind
    if(::bind(m_sock, addr->getAddr(), addr->getAddrLen())){
        SYLAR_LOG_ERROR(g_logger) << "bind error errrno=" << errno
                                  << " errstr=" << strerror(errno);
        return false;
    }
    getLocalAddress();
    return true;
}

// 封装connect，连接地址，可设置超时时间
bool Socket::connect(const Address::ptr addr, uint64_t timeout_ms){
    // 与bind类似，封装connect操作：检查socket - 调用connect
    m_localAddress = addr;
    // 检查socket
    if(!isValid()){
        // 如果当前socket无效，就创建一个新的socket
        newSock();
        if(SYLAR_UNLIKELY(!isValid())){
            return false;
        }
    }
    // 检查family
    if(SYLAR_UNLIKELY(addr->getFamily() != m_family)){
        SYLAR_LOG_ERROR(g_logger) << "connect sock.family("
                                  << m_family << ") addr.family(" << addr->getFamily()
                                  << ") not equal, addr=" << addr->toString();
        return false;
    }

    if(timeout_ms == (uint64_t)-1){
        // 没有设置超时时间，直接调用connect
        if(::connect(m_sock, addr->getAddr(), addr->getAddrLen())){
            SYLAR_LOG_ERROR(g_logger) << "sock=" << m_sock << " connect(" << addr->toString()
                                      << ") error errno=" << errno << " errstr=" << strerror(errno);
            // 调用失败时需关闭socket
            close();
            return false;
        }
    } else {
        // 设置了超时时间，调用connect_with_timeout
        if(::connect_with_timeout(m_sock, addr->getAddr(), addr->getAddrLen(), timeout_ms)){
            SYLAR_LOG_ERROR(g_logger) << "sock=" << m_sock << " connect(" << addr->toString()
                                      << ") timeout=" << timeout_ms << " error errno="
                                      << errno << " errstr=" << strerror(errno);
            close();
            return false;
        }
    }
    m_isConnected = true;
    // 更新connect的远端地址和本地地址
    getLocalAddress();
    getRemoteAddress();
    return true;
}

// 重新连接远端地址
bool Socket::reconnect(uint64_t timeout_ms){
    if(!m_remoteAddress){
        SYLAR_LOG_ERROR(g_logger) << "reconnect: remote address is null";
        return false;
    }
    m_localAddress.reset();
    return connect(m_remoteAddress, timeout_ms);
}

// 封装listen，监听socket
bool Socket::listen(int backlog){
    if(!isValid()){
        SYLAR_LOG_ERROR(g_logger) << "listen error sock=-1";
        return false;
    }
    if(::listen(m_sock, backlog)){
        SYLAR_LOG_ERROR(g_logger) << "listen error errno=" << errno
                                  << " errstr=" << strerror(errno);
        return false;
    }
    return true;
}

// 封装close，关闭socket
bool Socket::close(){
    if(!m_isConnected && m_sock == -1){
        // socket未连接，不需要关闭
        return true;
    }
    m_isConnected = false;
    // 调用close
    if(m_sock != -1){
        ::close(m_sock);
        m_sock = -1;
    }
    return false;
}

// send
int Socket::send(const void *buf, size_t len, int flags){
    if(isConnected()){
        return ::send(m_sock, buf, len, flags);
    }
    return -1;
}

int Socket::send(const iovec *buf, size_t len, int flags){
    // sendmsg
    if(isConnected()){
        msghdr msg;
        memset(&msg, 0, sizeof(msg));
        msg.msg_iov = (iovec*)buf;
        msg.msg_iovlen = len;
        return ::sendmsg(m_sock, &msg, flags);
    }
    return -1;
}

int Socket::sendTo(const void *buf, size_t len, const Address::ptr toAddr, int flags){
    if(isConnected()){
        return ::sendto(m_sock, buf, len, flags, toAddr->getAddr(), toAddr->getAddrLen());
    }
    return -1;   
}

int Socket::sendTo(const iovec *buf, size_t len, const Address::ptr toAddr, int flags){
    // sendmsg
    if(isConnected()){
        msghdr msg;
        memset(&msg, 0, sizeof(msg));
        msg.msg_iov = (iovec*)buf;
        msg.msg_iovlen = len;
        // to地址写入msg
        msg.msg_name = toAddr->getAddr();
        msg.msg_namelen = toAddr->getAddrLen();
        return ::sendmsg(m_sock, &msg, flags);
    }
    return -1; 
}

// recv
int Socket::recv(void *buf, size_t len, int flags){
    if(isConnected()){
        return ::recv(m_sock, buf, len, flags);
    }
    return -1;    
}

int Socket::recv(iovec *buf, size_t len, int flags){
    // recvmsg
    if(isConnected()){
        msghdr msg;
        memset(&msg, 0, sizeof(msg));
        msg.msg_iov = (iovec*)buf;
        msg.msg_iovlen = len;
        return ::recvmsg(m_sock, &msg, flags);
    }
    return -1;   
}

int Socket::recvfrom(void *buf, size_t len, Address::ptr fromAddr, int flags){
    if(isConnected()){
        socklen_t len = fromAddr->getAddrLen();
        return ::recvfrom(m_sock, buf, len, flags, fromAddr->getAddr(), &len);
    }
    return -1;     
}

int Socket::recvfrom(iovec *buf, size_t len, Address::ptr fromAddr, int flags){
    // recvmsg
    if(isConnected()){
        msghdr msg;
        memset(&msg, 0, sizeof(msg));
        msg.msg_iov = (iovec*)buf;
        msg.msg_iovlen = len;
        msg.msg_name = fromAddr->getAddr();
        msg.msg_namelen = fromAddr->getAddrLen();
        return ::recvmsg(m_sock, &msg, flags);
    }
    return -1;  
}

// 获取连接的远端地址
Address::ptr Socket::getRemoteAddress(){
    if(m_remoteAddress){
        // 已经有了远端地址
        return m_remoteAddress;
    }

    // 没有远端地址，需要创建一个
    Address::ptr result;
    switch(m_family){
        case AF_INET:
            result.reset(new IPv4Address());
            break;
        case AF_INET6:
            result.reset(new IPv6Address());
            break;
        case AF_UNIX:
            result.reset(new UnixAddress());
            break;
        default:
            result.reset(new UnknownAddress(m_family));
            break;
    }

    // 调用getpeername获取远端地址
    socklen_t addrlen = result->getAddrLen();
    if(getpeername(m_sock, result->getAddr(), &addrlen)){
        SYLAR_LOG_ERROR(g_logger) << "getpeername error sock=" << m_sock
                                  << " errno=" << errno << " errstr=" << strerror(errno);
        return Address::ptr(new UnknownAddress(m_family));
    }
    if(m_family == AF_UNIX){
        // Unix地址需要单独设置地址长度
        UnixAddress::ptr addr = std::dynamic_pointer_cast<UnixAddress>(result);
        addr->setAddrLen(addrlen);
    }
    m_remoteAddress = result;
    return m_remoteAddress;
}

// 获取连接的本地地址
Address::ptr Socket::getLocalAddress(){
    // 同getRemoteAddress，但调用getsockname获取本地地址
    if(m_localAddress){
        return m_localAddress;
    }

    // 没有本地地址，需要创建一个
    Address::ptr result;
    switch(m_family){
        case AF_INET:
            result.reset(new IPv4Address());
            break;
        case AF_INET6:
            result.reset(new IPv6Address());
            break;
        case AF_UNIX:
            result.reset(new UnixAddress());
            break;
        default:
            result.reset(new UnknownAddress(m_family));
            break;
    }

    // 调用getpeername获取远端地址
    socklen_t addrlen = result->getAddrLen();
    if(getsockname(m_sock, result->getAddr(), &addrlen)){
        SYLAR_LOG_ERROR(g_logger) << "getpeername error sock=" << m_sock
                                  << " errno=" << errno << " errstr=" << strerror(errno);
        return Address::ptr(new UnknownAddress(m_family));
    }
    if(m_family == AF_UNIX){
        // Unix地址需要单独设置地址长度
        UnixAddress::ptr addr = std::dynamic_pointer_cast<UnixAddress>(result);
        addr->setAddrLen(addrlen);
    }
    m_localAddress = result;
    return m_localAddress;
}

// 返回当前socket是否有效
bool Socket::isValid() const{
    return (m_sock != -1);
}

// 返回socket错误
int Socket::getError(){
    int error = 0;
    socklen_t len = sizeof(error);
    // 通过getsockopt获取error
    if(!getOption(SOL_SOCKET, SO_ERROR, &error, &len)){
        error = errno;
    }
    return error;
}

// 输出信息到流中
std::ostream& Socket::dump(std::ostream& os) const {
    os << "[Socket sock=" << m_sock
       << " is_connected=" << m_isConnected
       << " family=" << m_family
       << " type=" << m_type
       << " protocol=" << m_protocol;
    if(m_localAddress){
        os << " local_address=" << m_localAddress->toString();
    }
    if(m_remoteAddress){
        os << " remote_address=" << m_remoteAddress->toString();
    }
    os << "]";
    return os;
}

std::string Socket::toString() const {
    std::stringstream ss;
    dump(ss);
    return ss.str();
}

// 取消读
bool Socket::cancelRead(){
    return IOManager::GetThis()->cancelEvent(m_sock, IOManager::READ);
}

// 取消写
bool Socket::cancelWrite(){
    return IOManager::GetThis()->cancelEvent(m_sock, IOManager::WRITE);
}

// 取消accept
bool Socket::cancelAccept(){
    return IOManager::GetThis()->cancelEvent(m_sock, IOManager::READ);
}

// 取消所有事件
bool Socket::cancelAll(){
    return IOManager::GetThis()->cancelAll(m_sock);
}

// 初始化socket
void Socket::initSock(){
    int val = 1;
    setOption(SOL_SOCKET, SO_REUSEADDR, val);
    if(m_type == SOCK_STREAM){
        // 针对TCP需要初始化额外内容
        // 如果不设置TCP_NODELY，TCP会延迟发送（期间缓存一组数据后一次性发送），这里选择不延迟
        setOption(IPPROTO_TCP, TCP_NODELAY, val);
    }
}

// 创建socket
void Socket::newSock(){
    // 封装socket
    m_sock = socket(m_family, m_type, m_protocol);
    if(SYLAR_UNLIKELY(m_sock == -1)){
        SYLAR_LOG_ERROR(g_logger) << "socket(" << m_family
            << ", " << m_type << ", " << m_protocol << ") errno="
            << errno << " errstr=" << strerror(errno);
    } else {
        initSock();
    }
}

// 接收一个int类型的sockfd来初始化自身
bool Socket::init(int sock){
    FdCtx::ptr ctx = FdMgr::GetInstance()->get(sock);
    if(ctx && ctx->isSocket() && !ctx->isClose()){
        m_sock = sock;
        m_isConnected = true;
        initSock();
        getLocalAddress();
        getRemoteAddress();
        return true;
    }
    return false;
}


// 重载Socket opeartor<<
std::ostream& operator<<(std::ostream& os, const Socket& sock){
    return sock.dump(os);
}

}