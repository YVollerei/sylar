#include "http_server.h"
#include "chat_servlet.h"
#include "ws_server.h"
#include "resource_servlet.h"
#include "log.h"
#include "config.h"
#include "llm.h"

static sylar::Logger::ptr g_logger = SYLAR_LOG_ROOT();

void run() {
    SYLAR_LOG_INFO(g_logger) << "Run";
    
    // 创建HTTP服务器
    sylar::http::HttpServer::ptr http_server(new sylar::http::HttpServer(true));
    sylar::Address::ptr addr = sylar::Address::LookupAnyIPAddress("0.0.0.0:8080");
    if(!addr) {
        SYLAR_LOG_ERROR(g_logger) << "get address error";
        return;
    }  
    // 绑定HTTP服务器
    while(!http_server->bind(addr)) {
        SYLAR_LOG_ERROR(g_logger) << "bind " << *addr << " fail";
        sleep(1);
    }
    // 配置HTTP静态文件服务
    auto http_sd = http_server->getServletDispatch();
    sylar::http::ResourceServlet::ptr rslt(new sylar::http::ResourceServlet("."));
    http_sd->addGlobServlet("/chatroom/*", rslt);
    

    // 创建WebSocket服务器（使用不同端口）
    sylar::http::WSServer::ptr ws_server(new sylar::http::WSServer);
    sylar::Address::ptr ws_addr = sylar::Address::LookupAnyIPAddress("0.0.0.0:8081");
    if(!ws_addr) {
        SYLAR_LOG_ERROR(g_logger) << "get ws address error";
        return;
    }
    // 绑定WebSocket服务器
    while(!ws_server->bind(ws_addr)) {
        SYLAR_LOG_ERROR(g_logger) << "bind ws " << *ws_addr << " fail";
        sleep(1);
    }
    // 配置WebSocket服务
    sylar::http::ServletDispatch::ptr ws_sd = ws_server->getWSServletDispatch();
    chat::ChatWSServlet::ptr slt = std::make_shared<chat::ChatWSServlet>();
    ws_sd->addServlet("/chatroom", slt);


    SYLAR_LOG_INFO(g_logger) << "Start HTTP server on port 8080 and WebSocket server on port 8081"; 
    // 启动HTTP服务器
    http_server->start();
    // 启动WebSocket服务器
    ws_server->start();
}


int main(int argc, char** argv){
    // 加载LLM配置
    sylar::Config::LoadFromYaml(YAML::LoadFile("/home/yu/proj/Sylar/mySylar/bin/conf/llm.yml"));
    
    sylar::IOManager iom(2);
    iom.schedule(run);
    return 0;
}