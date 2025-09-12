#pragma once

#include <memory>
#include "ws_servlet.h"

namespace chat{

class ChatWSServlet: public sylar::http::WSServlet{
public:
    using ptr = std::shared_ptr<ChatWSServlet>;

    ChatWSServlet();

    virtual int32_t onConnect(sylar::http::HttpRequest::ptr header,
                              sylar::http::WSSession::ptr session) override;

    virtual int32_t onClose(sylar::http::HttpRequest::ptr header,
                            sylar::http::WSSession::ptr session) override;
                            
    virtual int32_t handle(sylar::http::HttpRequest::ptr header,
                           sylar::http::WSFrameMessage::ptr msg,
                           sylar::http::WSSession::ptr session) override;

private:
    // 请求deepseek
    std::string callDeepSeekAPI(const std::string& question);

};



}