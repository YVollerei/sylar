#include "http_server.h"
#include "resource_servlet.h"
#include "log.h"

static sylar::Logger::ptr g_logger = SYLAR_LOG_ROOT();

void run() {
    sylar::http::HttpServer::ptr server(new sylar::http::HttpServer(true));
    sylar::Address::ptr addr = sylar::Address::LookupAnyIPAddress("0.0.0.0:8080");
    while(!server->bind(addr)) {
        sleep(1);
    }
    auto sd = server->getServletDispatch();
    // 将 / 映射到 bin/chatroom 目录下的静态页面
    sylar::http::ResourceServlet::ptr rs(new sylar::http::ResourceServlet("."));
    sd->addGlobServlet("/chatroom/*", [rs](sylar::http::HttpRequest::ptr req,
                                   sylar::http::HttpResponse::ptr rsp,
                                   sylar::http::HttpSession::ptr session){
        return rs->handle(req, rsp, session);
    });

    server->start();
}

int main(int argc, char** argv){
    sylar::IOManager iom(2);
    iom.schedule(run);
    return 0;
}