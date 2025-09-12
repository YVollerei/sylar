#pragma once

#include "servlet.h"


namespace sylar{
namespace http{

class ResourceServlet: public Servlet {
public:
    using ptr = std::shared_ptr<ResourceServlet>;

    // 构造函数，传入请求的资源路径
    ResourceServlet(const std::string& path);

    // 处理请求，返回是否处理成功
    // · request: Http请求
    // · response: Http响应
    // · session: Http连接
    int32_t handle(HttpRequest::ptr request, HttpResponse::ptr response,
        HttpSession::ptr session) override;

private:
    // 资源路径
    std::string m_path;
};

}
}