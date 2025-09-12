#include "http_server.h"
#include "log.h"

static sylar::Logger::ptr g_logger = SYLAR_LOG_NAME("system");

namespace sylar{
namespace http{

// 构造函数
HttpServer::HttpServer(bool keepAlive, IOManager* ioworker, IOManager* acceptWorker)
    : TcpServer(ioworker, acceptWorker)
    , m_isKeepAlive(keepAlive){
    m_dispatch.reset(new ServletDispatch);
    m_type = "http";
}

// 重写handleClient
void HttpServer::handleClient(Socket::ptr client){
    // SYLAR_LOG_DEBUG(g_logger) << "HttpServer::handleClient client=" << *client;
    HttpSession::ptr session(new HttpSession(client));
    do{
        // -接收请求
        auto req = session->recvRequest();
        if(!req){
            SYLAR_LOG_DEBUG(g_logger) << "recv http request fail, errno=" << errno
                << " errstr=" << strerror(errno)
                << " client:" << *client << " keep_alive=" << m_isKeepAlive;
            break; 
        }
        // SYLAR_LOG_DEBUG(g_logger) << '\n' << req->toString();

        // -创建响应并发送
        HttpResponse::ptr rsp(new HttpResponse(req->getVersion(),
                req->isClose() || !m_isKeepAlive));
        // rsp->setBody("hello sylar");

        // 调用ServletDispatch::handle
        m_dispatch->handle(req, rsp, session);

        session->sendResponse(rsp);

        if(req->isClose()){
            break;
        }
    } while(m_isKeepAlive);
    session->close();
}


}
}