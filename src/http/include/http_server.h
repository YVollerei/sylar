#pragma once

#include "http_session.h"
#include "servlet.h"
#include "tcp_server.h"


namespace sylar{
namespace http{


class HttpServer: public TcpServer{
public:
    using ptr = std::shared_ptr<HttpServer>;

    // 构造函数
    HttpServer(bool keepAlive = false, 
            IOManager* ioworker = IOManager::GetThis(), 
            IOManager* acceptWorker = IOManager::GetThis());

    // 设置ServletDispatch
    ServletDispatch::ptr getServletDispatch() const { return m_dispatch; }

    // 设置ServletDispatch
    void setServletDispatch(ServletDispatch::ptr v) { m_dispatch = v; }

protected:
    // 重写handleClient
    virtual void handleClient(Socket::ptr client) override;

private:
    // 是否支持长连接
    bool m_isKeepAlive;
    // Servlet分发器
    ServletDispatch::ptr m_dispatch;
};



}
}