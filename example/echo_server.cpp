#include "tcp_server.h"
#include "iomanager.h"
#include "log.h"
#include "address.h"
#include "bytearray.h"


static sylar::Logger::ptr g_logger = SYLAR_LOG_ROOT();


class EchoServer: public sylar::TcpServer{
public:
    EchoServer(int type);

    void handleClient(sylar::Socket::ptr client) override;

private:
    // 服务器类型
    int m_type;
};


EchoServer::EchoServer(int type)
    : m_type(type){
}

// 重写handleClient方法，处理客户端请求
void EchoServer::handleClient(sylar::Socket::ptr client){
    SYLAR_LOG_INFO(g_logger) << "handleClient: " << *client;
    sylar::ByteArray::ptr ba(new sylar::ByteArray);

    // 循环等待客户端通信
    while(true){
        // 清空ByteArray（重置ByteArray）
        ba->clear();

        std::vector<iovec> iovs;
        // 获取写缓冲区
        ba->getWriteBuffers(iovs, 1024);

        // 从客户端recv，写入ByteArray写缓冲区
        int rt = client->recv(&iovs[0], iovs.size());
        if(rt == 0){
            // 客户端主动关闭连接
            SYLAR_LOG_INFO(g_logger) << "client close: " << *client;
            break;
        } else if(rt < 0){
            // recv错误
            SYLAR_LOG_INFO(g_logger) << "client error rt=" << rt
                << " errno=" << errno << " errstr=" << strerror(errno);
            break;
        }

        // 输出ByteArray
        // 更新ByteArray的m_size
        ba->setPosition(ba->getPosition() + rt);
        // position设回0，准备toString
        ba->setPosition(0);

        // SYLAR_LOG_INFO(g_logger) << "recv rt=" << rt << " data=" << std::string((char*)iovs[0].iov_base, rt);
        if(m_type == 1){
            // type为文本，输出为文本字符串
            std::cout << ba->toString() << "\n";
        } else {
            // type为二进制，输出为16进制字符串
            std::cout << ba->toHexString() << "\n";
        }
        // 刷新流缓冲区
        std::cout.flush();
    }
}


// 服务器类型，默认为1
// · type == 1: 解析文本
// · type == 2: 解析二进制
int type = 1;

void run(){
    // SYLAR_LOG_INFO(g_logger) << "server type=" << type;
    auto addr = sylar::Address::LookupAny("0.0.0.0:8042");
    EchoServer::ptr es(new EchoServer(type));
    
    while(!es->bind(addr)){
        SYLAR_LOG_INFO(g_logger) << "echo_server bind fail, fail address=" << *addr;
        sleep(2);
    }
    es->start();
}

int main(int argc, char** argv){
    if(argc < 2){
        SYLAR_LOG_INFO(g_logger) << "used as[" << argv[0] << " -t] or [" << argv[0] << " -b]";
        return 0;
    }

    if(!strcmp(argv[1], "-b")){
        type = 2;
    }

    sylar::IOManager iom(2);
    iom.schedule(run);

    return 0;
}