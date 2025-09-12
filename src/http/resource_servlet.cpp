#include "resource_servlet.h"
#include <iostream>
#include <string>
#include <sstream>
#include <fstream>
#include <unordered_map>
#include <algorithm>
#include <cctype>
#include <sys/stat.h>
#include "log.h"

static sylar::Logger::ptr g_logger = SYLAR_LOG_ROOT();


namespace sylar{
namespace http{

// 构造函数，传入请求的资源路径
ResourceServlet::ResourceServlet(const std::string& path)
    : Servlet("ResourceServlet")
    , m_path(path){
}

// 处理请求，返回是否处理成功
// · request: Http请求
// · response: Http响应
// · session: Http连接
int32_t ResourceServlet::handle(HttpRequest::ptr request, 
                                HttpResponse::ptr response,
                                HttpSession::ptr session){
    // 规范化请求路径，去除前导 '/'
    std::string req_path = request->getPath();
    if(!req_path.empty() && req_path[0] == '/'){
        req_path = req_path.substr(1);
    }

    // 拼接物理路径
    std::string path = m_path + '/' + req_path;
    SYLAR_LOG_DEBUG(g_logger) << "handle path: " << path;

    if(path.find("..") != std::string::npos){
        // 尝试访问上层路径，认为其非法
        response->setBody("Invalid path");
        response->setStatus(HttpStatus::NOT_FOUND);
        return -1;
    }

    // 若请求命中目录，则默认返回 index.html
    {
        struct stat st;
        if(::stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode)){
            if(req_path.empty() || (!req_path.empty() && req_path.back() == '/')){
                path += "index.html";
            } else {
                path += "/index.html";
            }
            SYLAR_LOG_DEBUG(g_logger) << "resolved directory to file path=" << path;
        }
    }

    // 扩展名 -> content-type 映射
    static const std::unordered_map<std::string, std::string> kMimeTypes = {
        {".html", "text/html; charset=utf-8"},
        {".htm",  "text/html; charset=utf-8"},
        {".css",  "text/css"},
        {".js",   "application/javascript"},
        {".json", "application/json"},
        {".png",  "image/png"},
        {".jpg",  "image/jpeg"},
        {".jpeg", "image/jpeg"},
        {".gif",  "image/gif"},
        {".svg",  "image/svg+xml"},
        {".ico",  "image/x-icon"},
        {".webp", "image/webp"},
        {".txt",  "text/plain; charset=utf-8"},
        {".wasm", "application/wasm"},
        {".map",  "application/octet-stream"}
    };

    auto getMime = [&](const std::string& filepath){
        auto pos = filepath.find_last_of('.');
        if(pos == std::string::npos){
            return std::string("application/octet-stream");
        }
        std::string ext = filepath.substr(pos);
        // 小写化扩展名
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c){ return std::tolower(c); });
        auto it = kMimeTypes.find(ext);
        if(it != kMimeTypes.end()){
            return it->second;
        }
        return std::string("application/octet-stream");
    };

    // 尝试打开指定路径（以二进制读取，兼容图片等）
    std::ifstream ifs(path, std::ios::binary);
    if(!ifs){
        // 回退到 404.html，并返回 404 状态
        std::string not_found_path = m_path + "/chatroom/404.html";
        std::ifstream eifs(not_found_path, std::ios::binary);
        if(eifs){
            std::string body((std::istreambuf_iterator<char>(eifs)), std::istreambuf_iterator<char>());
            response->setBody(body);
            response->setHeader("content-type", "text/html; charset=utf-8");
            response->setStatus(HttpStatus::NOT_FOUND);
            return 0;
        }

        response->setBody("Invalid file");
        response->setStatus(HttpStatus::NOT_FOUND);
        return -1;
    }
    // 读取文件到字符串
    std::string body((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());

    response->setBody(body);
    response->setHeader("content-type", getMime(path));
    response->setStatus(HttpStatus::OK);

    return 0;
}

}
}