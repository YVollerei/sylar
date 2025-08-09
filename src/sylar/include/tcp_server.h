#pragma once

#include <memory>
#include <functional>
#include <vector>
#include <string>
#include "socket.h"
#include "iomanager.h"
#include "address.h"
#include "noncopyable.h"


namespace sylar{

class TcpServer: public std::enable_shared_from_this<TcpServer>, public Noncopyable {
public:
    using ptr = std::shared_ptr<TcpServer>;

    // 构造函数
    TcpServer(IOManager* ioworker = IOManager::GetThis(), 
              IOManager* acceptWorker = IOManager::GetThis());

    // 析构函数
    virtual ~TcpServer();

    // 绑定地址，返回绑定是否成功
    virtual bool bind(Address::ptr addr);

    // 绑定一组地址，只有全部bind成功才返回true
    // fail: 存放绑定失败的地址
    virtual bool bind(std::vector<Address::ptr> addrs, std::vector<Address::ptr> fails);

    // 启动服务（需要bind成功后才能执行）
    virtual bool start();

    // 停止服务
    virtual void stop();

    // 获取/设置超时时间
    uint64_t getRecvTimeout() const { return m_recvTimeout; }
    void setRecvTimeout(uint64_t v) { m_recvTimeout = v; }

    // 获取/设置服务器名称
    std::string getName() const { return m_name; }
    void setName(const std::string& v) { m_name = v; }

    // 是否停止
    bool isStop() const { return m_isStop; }

    // 获取监听Socket
    std::vector<Socket::ptr> getSocks() const { return m_socks; }

protected:
    // 开始接受连接（对listen中的socket进行accept操作）
    // · 监听socket
    virtual void startAccept(Socket::ptr sock);

    // 处理新连接的Socket（accept时对客户端socket执行的操作）
    // · client: 客户端socket
    virtual void handleClient(Socket::ptr client);

private:
    // 监听Socket数组
    std::vector<Socket::ptr> m_socks;
    // 负责对新连接的Socket进行处理的调度器（调度器可作为线程池使用）
    IOManager* m_ioworker;
    // 负责Socket接收连接的调度器（调度start与stop相关操作）
    IOManager* m_acceptWorker;
    // 接收超时时间（ms），连接超时或客户端长时间未通信后断开连接
    uint64_t m_recvTimeout;
    // 服务器名称
    std::string m_name;

    // 服务器是否停止
    bool m_isStop;

protected:
    // 服务器类型
    std::string m_type = "tcp";
};


}