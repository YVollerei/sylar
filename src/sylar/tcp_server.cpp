#include "tcp_server.h"
#include "log.h"
#include "config.h"


static sylar::Logger::ptr g_logger = SYLAR_LOG_NAME("system");


// 配置项：服务器超时时间，默认2min
static sylar::ConfigVar<uint64_t>::ptr g_tcp_server_recv_timeout = 
    sylar::Config::Lookup("tcp_server.recv_timeout", (uint64_t)(60 * 1000 * 2), 
            "tcp server recv timeout");


namespace sylar{


// 构造函数
TcpServer::TcpServer(IOManager* ioworker, IOManager* acceptWorker)
    : m_ioworker(ioworker)
    , m_acceptWorker(acceptWorker)
    , m_recvTimeout(g_tcp_server_recv_timeout->getValue())
    , m_name("sylar/1.0.0")
    , m_isStop(true){
}

// 析构函数
TcpServer::~TcpServer(){
    // 关闭全部socket，防止socket泄漏
    for(auto& sock : m_socks){
        sock->close();
    }
    m_socks.clear(); 
}

// 绑定地址，返回绑定是否成功
bool TcpServer::bind(Address::ptr addr){
    // 创建一个TCP socket
    Socket::ptr sock = Socket::CreateTCP(addr);

    // 将地址绑定到创建的TCP socket上
    if(!sock->bind(addr)){
        SYLAR_LOG_ERROR(g_logger) << "bind fail errno="
            << errno << " errstr=" << strerror(errno)
            << " addr=[" << addr->toString() << "]";
        return false;
    }

    // 对bind完的socket创建监听
    if(!sock->listen()){
        SYLAR_LOG_ERROR(g_logger) << "listen fail errno="
            << errno << " errstr=" << strerror(errno)
            << " addr=[" << addr->toString() << "]";
        return false;
    }

    // bind成功加入m_socks，并日志socket信息
    m_socks.push_back(sock);
    SYLAR_LOG_INFO(g_logger) << "type=" << m_type
        << " name=" << m_name
        << " server bind success: " << *sock;

    return true;
}

// 绑定一组地址，只有全部bind成功才返回true
// fail: 存放绑定失败的地址
bool TcpServer::bind(std::vector<Address::ptr> addrs, std::vector<Address::ptr> fails){
    for(auto& addr : addrs){
        if(!bind(addr)){
            fails.push_back(addr);
        }
    }

    if(!fails.empty()){
        // 存在bind失败的sock
        m_socks.clear();
        // 只有全部bind成功才返回true
        return false;
    }

    return true;
}

// 启动服务（需要bind成功后才能执行）
bool TcpServer::start(){
    if(!m_isStop){
        return true;
    }

    m_isStop = false;
    // 启动所有Socket
    for(auto& sock : m_socks){
        // 将startAccept作为被调度的协程，在协程中进行accept操作
        m_acceptWorker->schedule(std::bind(&TcpServer::startAccept,
                    shared_from_this(), sock));
    }
    return true;
}

// 停止服务
void TcpServer::stop(){
    m_isStop = true;
    // shared_from_this防止stop结束前TCPServer被释放
    auto self = shared_from_this();
    m_acceptWorker->schedule([this, self](){
        for(auto& sock : m_socks){
            sock->cancelAll();
            sock->close();
        }
        m_socks.clear();
    });
}

// 开始接受连接（对listen中的socket进行accept操作）
void TcpServer::startAccept(Socket::ptr sock){
    // 只要Server没停止，就不断accept客户端连接并对其进行处理
    while(!m_isStop){
        Socket::ptr client = sock->accept();
        if(client){
            // 设置客户端socket接受超时时间
            client->setRecvTimeout(m_recvTimeout);
            // 传递shared_from_this保证在handleClient结束之前TCPServer不被释放
            m_ioworker->schedule(std::bind(&TcpServer::handleClient, 
                        shared_from_this(), client));
        } else {
            // accept失败
            SYLAR_LOG_ERROR(g_logger) << "accept errno=" << errno
                << " errstr=" << strerror(errno);
        }
    }
}

// 处理新连接的Socket（accept时对客户端socket执行的操作）
void TcpServer::handleClient(Socket::ptr client){
    // 具体操作留给TcpServer的派生类实现
    SYLAR_LOG_INFO(g_logger) << "handleClient: " << *client;
}

}