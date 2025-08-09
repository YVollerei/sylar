#pragma once

#include "http.h"
#include "socket_stream.h"
#include <memory>


namespace sylar{
namespace http{

class HttpSession: public SocketStream{
public:
    using ptr = std::shared_ptr<HttpSession>;

    // 构造函数
    HttpSession(Socket::ptr sock, bool ownner = true);

    // 接收Http请求
    HttpRequest::ptr recvRequest();

    // 发送Http响应
    int sendResponse(HttpResponse::ptr rsp);
};

}
}


