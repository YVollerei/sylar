#pragma once

#include <memory>
#include <functional>
#include <vector>
#include <string>
#include <unordered_map>
#include "http.h"
#include "http_session.h"
#include "mutex.h"


namespace sylar{
namespace http{


// Servlet封装
class Servlet{
public:
    using ptr = std::shared_ptr<Servlet>;

    // 构造函数
    Servlet(const std::string& name)
        :m_name(name){
    }

    // 虚析构函数
    virtual ~Servlet(){}

    // 处理请求，返回是否处理成功
    // · request: Http请求
    // · response: Http响应
    // · session: Http连接
    virtual int32_t handle(HttpRequest::ptr request, HttpResponse::ptr response,
                           HttpSession::ptr session) = 0;

    const std::string& getName() const { return m_name; }

protected:
    // 名称
    std::string m_name;
};

// 函数式Servlet，以回调函数形式进行handle
class FunctionServlet: public Servlet{
public:
    using ptr = std::shared_ptr<FunctionServlet>;
    using callback = std::function<int32_t(HttpRequest::ptr request, 
                           HttpResponse::ptr response, HttpSession::ptr session)>;

    // 构造函数
    FunctionServlet(callback cb);

    // 重写handle
    virtual int32_t handle(HttpRequest::ptr request, HttpResponse::ptr response,
                           HttpSession::ptr session) override;

private:
    // handle的回调函数
    callback m_cb;
};



// Servlet分发器
class ServletDispatch: public Servlet{
public:
    using ptr = std::shared_ptr<ServletDispatch>;
    using RWMutexType = RWMutex;

    // 构造函数
    ServletDispatch();

    // 重写handle
    virtual int32_t handle(HttpRequest::ptr request, HttpResponse::ptr response,
                           HttpSession::ptr session) override;    

    // 添加Servlet(精准/模糊匹配、普通/函数式Servlet)
    void addServlet(const std::string& uri, Servlet::ptr slt);
    void addServlet(const std::string& uri, FunctionServlet::callback cb);
    void addGlobServlet(const std::string& uri, Servlet::ptr slt);
    void addGlobServlet(const std::string& uri, FunctionServlet::callback cb);

    // 删除Servlet
    void delServlet(const std::string& uri);
    void delGlobServlet(const std::string& uri);

    // 获取Servlet
    Servlet::ptr getServlet(const std::string& uri);
    Servlet::ptr getGlobServlet(const std::string& uri);
    // 获取一个匹配的Servlet，按 精准匹配 > 模糊匹配 > 默认 的优先级返回
    Servlet::ptr getMatchedServlet(const std::string& uri);

    // 获取/设置默认Servlet
    Servlet::ptr getDefault() const { return m_default; }
    void setDefault(Servlet::ptr v) { m_default = v; }

private:
    // 读写锁
    RWMutexType m_mutex;
    // 精准匹配
    std::unordered_map<std::string, Servlet::ptr> m_datas;
    // 模糊匹配
    std::vector<std::pair<std::string, Servlet::ptr>> m_globs;
    // 默认Servlet
    Servlet::ptr m_default;
}; 


// NotFoundServlet，默认返回404
class NotFoundServlet: public Servlet{
public:
    using ptr = std::shared_ptr<NotFoundServlet>;

    // 构造函数
    NotFoundServlet(const std::string& name);

    // 重写handle
    virtual int32_t handle(HttpRequest::ptr request, HttpResponse::ptr response,
                           HttpSession::ptr session) override;

private:
    // 服务器名称
    std::string m_name;
    // 返回的消息体内容
    std::string m_content;
};




}
}