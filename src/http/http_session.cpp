#include "http_session.h"
#include "http_parser.h"


namespace sylar{
namespace http{


// 构造函数
HttpSession::HttpSession(Socket::ptr sock, bool ownner)
    : SocketStream(sock, ownner){
}

// 接收Http请求
HttpRequest::ptr HttpSession::recvRequest(){
    HttpRequestParser::ptr parser(new HttpRequestParser);

    // 缓冲区大小为请求报文（不包括消息体）的最大数据量（默认4k）
    uint64_t buff_size = HttpRequestParser::GetHttpRequestBufferSize();
    // uint64_t buff_size = 100;
    // 智能指针管理buffer
    std::shared_ptr<char> buffer(new char[buff_size], [](char* ptr){
        delete[] ptr;
    });
    char* data = buffer.get();

    // · 解析请求行与请求头
    // offset表示缓冲区中已读取但还未解析的数据量大小
    int offset = 0;
    do{
        // 读取报文
        // len表示缓冲区中所有数据量的大小（包括还未解析的）
        int len = read(data + offset, buff_size - offset);
        if(len < 0){
            close();
            return nullptr;
        }
        // 更新len: 本次新读入的 + 上次未解析完的
        len += offset;

        // 解析报文（execute后已经解析完成的数据会从data中移除）
        size_t nparse = parser->execute(data, len);
        if(parser->hasError()){
            close();
            return nullptr;
        }
        offset = len - nparse;

        if(offset == (int)buff_size){
            // 未解析的数据占满了缓冲区
            close();
            return nullptr;
        }

    }while(!parser->isFinished());

    // · 解析消息体（请求行与请求头解析完后，data中剩余的数据就是消息体）
    int64_t length = parser->getContentLength();
    if(length > 0){
        std::string body;
        body.resize(length);

        if(length >= offset){
            memcpy(&body[0], data, offset);
            // 将data中offset后面的数据读取出来
            if(readFixSize(&body[offset], length - offset)){
                close();
                return nullptr;
            }
        } else {
            memcpy(&body[0], data, length);
        }

        parser->getData()->setBody(body);
    }

    return parser->getData();
}

// 发送Http响应
int HttpSession::sendResponse(HttpResponse::ptr rsp){
    std::stringstream ss;
    ss << *rsp;
    std::string data = ss.str();
    return writeFixSize((void*)data.c_str(), data.size());
}


}
}