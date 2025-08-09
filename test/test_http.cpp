#include "http.h"
#include "log.h"
#include <iostream>


void testRequest(){
    sylar::http::HttpRequest::ptr req(new sylar::http::HttpRequest());
    req->setHeader("host", "www.baidu.com");
    req->setBody("hello sylar");
    req->dump(std::cout) << std::endl;
}

void testResponse(){
    sylar::http::HttpResponse::ptr rsp(new sylar::http::HttpResponse());
    rsp->setHeader("X-X", "sylar");
    rsp->setBody("hello sylar");
    rsp->setStatus((sylar::http::HttpStatus)400);
    rsp->setClose(false);

    rsp->dump(std::cout) << std::endl;
}



int main(){
    testRequest();
    std::cout << std::endl;
    testResponse();

    return 0;
}