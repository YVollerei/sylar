#include "servlet.h"
#include <fnmatch.h>



namespace sylar{
namespace http{


// 构造函数
FunctionServlet::FunctionServlet(callback cb)
    : Servlet("FunctionServlet")
    , m_cb(cb){
}

// 重写handle
int32_t FunctionServlet::handle(HttpRequest::ptr request, HttpResponse::ptr response,
                        HttpSession::ptr session){
    return m_cb(request, response, session);
}



// 构造函数
ServletDispatch::ServletDispatch()
    : Servlet("ServletDispatch"){
    // 默认Servlet为NotFoundServlet
    m_default.reset(new NotFoundServlet("sylar/1.0.0"));
}

// 重写handle
int32_t ServletDispatch::handle(HttpRequest::ptr request, HttpResponse::ptr response,
                        HttpSession::ptr session){
    // 寻找一个匹配的Servlet 
    auto slt = getMatchedServlet(request->getPath());
    
    // 调用Servlet的handle
    if(slt){
        slt->handle(request, response, session);
    }
    return 0;
}    

// 添加Servlet(精准/模糊匹配、普通/函数式Servlet)
void ServletDispatch::addServlet(const std::string& uri, Servlet::ptr slt){
    RWMutexType::WriteLock lock(m_mutex);
    m_datas[uri] = slt;
}

void ServletDispatch::addServlet(const std::string& uri, FunctionServlet::callback cb){
    RWMutexType::WriteLock lock(m_mutex);
    m_datas[uri].reset(new FunctionServlet(cb));
}

void ServletDispatch::addGlobServlet(const std::string& uri, Servlet::ptr slt){
    RWMutexType::WriteLock lock(m_mutex);

    // 先删除原先的
    for(auto it = m_globs.begin(); it != m_globs.end(); ++it){
        // fnmatch模糊匹配
        if(!fnmatch(it->first.c_str(), uri.c_str(), 0)){
            m_globs.erase(it);
            break;
        }
    }
    // 再重新插入
    m_globs.push_back(std::make_pair(uri, slt));
}

void ServletDispatch::addGlobServlet(const std::string& uri, FunctionServlet::callback cb){
    addGlobServlet(uri, std::make_shared<FunctionServlet>(cb));
}

// 删除Servlet
void ServletDispatch::delServlet(const std::string& uri){
    RWMutexType::WriteLock lock(m_mutex);
    m_datas.erase(uri);
}

void ServletDispatch::delGlobServlet(const std::string& uri){
    RWMutexType::WriteLock lock(m_mutex);
    for(auto it = m_globs.begin(); it != m_globs.end(); ++it){
        // fnmatch模糊匹配
        if(!fnmatch(it->first.c_str(), uri.c_str(), 0)){
            m_globs.erase(it);
            break;
        }
    }
}


// 获取Servlet
Servlet::ptr ServletDispatch::getServlet(const std::string& uri){
    RWMutexType::ReadLock lock(m_mutex);
    auto it = m_datas.find(uri);
    return it == m_datas.end() ? nullptr : it->second;
}

Servlet::ptr ServletDispatch::getGlobServlet(const std::string& uri){
    RWMutexType::ReadLock lock(m_mutex);

    for(auto it = m_globs.begin(); it != m_globs.end(); ++it){
        // fnmatch模糊匹配
        if(!fnmatch(it->first.c_str(), uri.c_str(), 0)){
            return it->second;
        }
    }
    return nullptr;
}

// 获取一个匹配的Servlet，按 精准匹配 > 模糊匹配 > 默认 的优先级返回
Servlet::ptr ServletDispatch::getMatchedServlet(const std::string& uri){
    RWMutexType::ReadLock lock(m_mutex);

    // 寻找精准匹配
    auto mit = m_datas.find(uri);
    if(mit != m_datas.end()){
        return mit->second;
    }

    // 寻找模糊匹配
    for(auto it = m_globs.begin(); it != m_globs.end(); ++it){
        // fnmatch模糊匹配
        if(!fnmatch(it->first.c_str(), uri.c_str(), 0)){
            return it->second;
        }
    }

    // 都没找到，返回默认
    return m_default;
}


// NotFoundServlet
// 构造函数
NotFoundServlet::NotFoundServlet(const std::string& name)
    : Servlet("NotFoundServlet")
    , m_name(name){
    m_content = "<html><head><title>404 Not Found"
        "</title></head><body><center><h1>404 Not Found</h1></center>"
        "<hr><center>" + name + "</center></body></html>";
}

// 重写handle
int32_t NotFoundServlet::handle(HttpRequest::ptr request, HttpResponse::ptr response,
                        HttpSession::ptr session){
    response->setStatus(HttpStatus::NOT_FOUND);
    response->setHeader("Server", m_name);
    response->setHeader("Content-Type", "text/html");
    response->setBody(m_content);
    return 0;           
}


}
}