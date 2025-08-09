#include "../sylar/hook.h"
#include "../sylar/log.h"
#include "../sylar/iomanager.h"
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <cstring>



sylar::Logger::ptr g_logger = SYLAR_LOG_ROOT();

void test_sleep(){
    SYLAR_LOG_INFO(g_logger) << "test sleep begin";
    sylar::IOManager iom;

    iom.schedule([](){
        sleep(2);
        SYLAR_LOG_INFO(g_logger) << "sleep 1";
    });

    iom.schedule([](){
        sleep(2);
        SYLAR_LOG_INFO(g_logger) << "sleep 2";
    });

    SYLAR_LOG_INFO(g_logger) << "test sleep end";
}


void test_hook(){
    int sock = socket(AF_INET, SOCK_STREAM, 0);

    sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(80);
    inet_pton(AF_INET, "115.239.210.27", &addr.sin_addr.s_addr);

    // test connect
    SYLAR_LOG_INFO(g_logger) << "begin connect";
    int rt = connect(sock, (const sockaddr*)&addr, sizeof(addr));
    SYLAR_LOG_INFO(g_logger) << "end connect, rt=" << rt << " errno=" << errno;
    if(rt){
        return;
    }

    // test send
    const char data[] = "GET / HTTP/1.0\r\n\r\n";
    SYLAR_LOG_INFO(g_logger) << "begin send";
    rt = send(sock, data, sizeof(data), 0);
    SYLAR_LOG_INFO(g_logger) << "end send, rt=" << rt << " errno=" << errno;
    if(rt = -1){
        SYLAR_LOG_INFO(g_logger) << "send fail";
        return;
    }

    // test recv
    std::string buff;
    buff.resize(4096);
    SYLAR_LOG_INFO(g_logger) << "begin recv";
    rt = recv(sock, &buff[0], buff.size(), 0);
    SYLAR_LOG_INFO(g_logger) << "end recv, rt=" << rt << " errno=" << errno;
    if(rt = -1){
        SYLAR_LOG_INFO(g_logger) << "recv fail";
        return;
    }
    buff.resize(rt);
    SYLAR_LOG_INFO(g_logger) << buff;
}


int main(){
    // test_sleep();

    // test_hook();

    // 只有以协程调度的方式运行hook才能生效
    sylar::IOManager iom;
    iom.schedule(test_hook);

    // SYLAR_LOG_INFO(g_logger) << "main end";

    return 0;
}