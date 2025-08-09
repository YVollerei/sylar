#include "../sylar/http/http_connection.h"
#include "../sylar/http/http_connection.h"
#include "../sylar/log.h"
#include "../sylar/iomanager.h"
#include "../sylar/address.h"
#include "../sylar/socket.h"




static sylar::Logger::ptr g_logger = SYLAR_LOG_ROOT();


void run(){
    // 创建服务端地址
    sylar::Address::ptr addr = sylar::Address::LookupAnyIPAddress("www.sylar.top:80");
    if(!addr){
        SYLAR_LOG_ERROR(g_logger) << "get addr error";
        return;
    }

    // 创建客户端的TCP Socket并connect服务端
    sylar::Socket::ptr sock = sylar::Socket::CreateTCP(addr);
    bool rt = sock->connect(addr);
    if(!rt){
        SYLAR_LOG_ERROR(g_logger) << "connect " << *addr << " failed";
        return;
    }

    // 设置request
    sylar::http::HttpConnection::ptr conn(new sylar::http::HttpConnection(sock));
    sylar::http::HttpRequest::ptr req(new sylar::http::HttpRequest);
    // req->setHeader("host", "www.baidu.com");
    req->setPath("/blog/");
    req->setHeader("host", "www.sylar.top");
    SYLAR_LOG_INFO(g_logger) << "req1: \n" << *req;

    // 发送请求并接收响应
    conn->sendRequest(req);
    auto rsp = conn->recvResponse();

    if(!rsp){
        SYLAR_LOG_INFO(g_logger) << "recv response error";
        return;
    }
    SYLAR_LOG_INFO(g_logger) << "rsp size: \n" << rsp->getHeader("content-length");
}


void test_connection(){
    auto r = sylar::http::HttpConnection::DoGet("http://www.sylar.top/blog/", 3000);
    SYLAR_LOG_INFO(g_logger) << "result=" << (int)r->result << " description=" << r->description
                             << " rsp_size=" << (r->response ? r->response->getBody().size() : 0);
    // if(r->response){
    //     for(auto i : r->response->getHeaders()){
    //         SYLAR_LOG_INFO(g_logger) << i.first << " - " << i.second;
    //     }
    // }
}


int main(){
    sylar::IOManager iom;
    // iom.schedule(run);
    iom.schedule(test_connection);


    return 0;
}