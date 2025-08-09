#include "../sylar/log.h"
#include "../sylar/iomanager.h"
#include "../sylar/address.h"
#include "../sylar/http/http_server.h"

static sylar::Logger::ptr g_logger = SYLAR_LOG_ROOT();

void run(){
    sylar::http::HttpServer::ptr server(new sylar::http::HttpServer(true));
    sylar::Address::ptr addr = sylar::Address::LookupAnyIPAddress("0.0.0.0:8042");
    while(!server->bind(addr)){
        sleep(2);
    }

    auto sd = server->getServletDispatch();
    sd->addServlet("/sylar/xx", [](sylar::http::HttpRequest::ptr req
                ,sylar::http::HttpResponse::ptr rsp
                ,sylar::http::HttpSession::ptr session){
        rsp->setBody(req->toString());
        return 0;
    });

    sd->addGlobServlet("/sylar/*", [](sylar::http::HttpRequest::ptr req
                ,sylar::http::HttpResponse::ptr rsp
                ,sylar::http::HttpSession::ptr session){
        rsp->setBody("Glob:\r\n" + req->toString());
        return 0;
    });

    server->start();
}


int main(){
    sylar::IOManager iom(1, true, "main");
    iom.schedule(run);

    return 0;
}
