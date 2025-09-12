#include "http.h"
#include <cstring>



namespace sylar{
namespace http{


// 将 字符串/字符指针方法名 转换为 Http方法枚举
HttpMethod StringToHttpMethod(const std::string& m){
#define XX(num, name, string) \
    if(strcmp(m.c_str(), #string) == 0){ \
        return HttpMethod::name; \
    }
    HTTP_METHOD_MAP(XX);
#undef XX
    return HttpMethod::INVALID_METHOD;
}

HttpMethod CharsToHttpMethod(const char* m){
#define XX(num, name, string) \
    if(strncmp(m, #string, strlen(#string)) == 0){ \
        return HttpMethod::name; \
    }
    HTTP_METHOD_MAP(XX);
#undef XX
    return HttpMethod::INVALID_METHOD;
}


// http-parser中HttpMethod可枚举（num从0开始）
// 这里定义一个字符串数组，索引对应num，值对应string
static const char* s_method_string[] = {
#define XX(num, name, string) #string,
    HTTP_METHOD_MAP(XX)
#undef XX
};

// 将 Http方法枚举/状态枚举 转换为 字符指针方法名
const char* HttpMethodToString(const HttpMethod& m){
    // 根据索引从数组中找到方法名字符串
    uint32_t idx = (uint32_t)m;
    if(idx >= (sizeof(s_method_string) / sizeof(s_method_string[0]))){
        return "<unknow>";
    }
    return s_method_string[idx];
}

const char* HttpStatusToString(const HttpStatus& s){
    switch(s){
#define XX(code, name, msg) \
    case HttpStatus::name: \
        return #name;
        HTTP_STATUS_MAP(XX);
#undef XX
    default:
        return "<unknow>";
    }
}


// 忽略大小写比较的仿函数
bool CaseInsensitiveLess::operator()(const std::string& lhs, const std::string& rhs) const {
    return strcasecmp(lhs.c_str(), rhs.c_str()) < 0;
}

// 辅助函数，将字符串转换为全小写
const std::string& toLowerString(std::string& str) {
    std::transform(str.begin(), str.end(), str.begin(), [](unsigned char c) {
        return std::tolower(c);
    });
    return str;
}

// 构造函数
HttpRequest::HttpRequest(uint8_t version, bool close)
    : m_method(HttpMethod::GET)
    , m_version(version)
    , m_close(close)
    , m_websocket(false)
    , m_parserParamFlag(0)
    , m_path("/"){
}

// 设置key对应的请求头部/请求参数/请求Cookie
void HttpRequest::setHeader(const std::string& key, const std::string& val){
    m_headers[key] = val;
}

void HttpRequest::setParam(const std::string& key, const std::string& val){
    m_params[key] = val;
}

void HttpRequest::setCookie(const std::string& key, const std::string& val){
    m_cookies[key] = val;
}

// 获取key对应的请求头部/请求参数/请求Cookie，如果不存在则返回默认值def
std::string HttpRequest::getHeader(const std::string& key, const std::string& def) const {
    auto it = m_headers.find(key);
    return it == m_headers.end() ? def : it->second;
}

std::string HttpRequest::HttpRequest::getParam(const std::string& key, const std::string& def) const {
    auto it = m_params.find(key);
    return it == m_params.end() ? def : it->second; 
}

std::string HttpRequest::getCookie(const std::string& key, const std::string& def) const {
    auto it = m_cookies.find(key);
    return it == m_cookies.end() ? def : it->second;
}

// 删除key对应的请求头部/请求参数/请求Cookie
void HttpRequest::delHeader(const std::string& key){
    m_headers.erase(key);
}

void HttpRequest::delParam(const std::string& key){
    m_params.erase(key);
}

void HttpRequest::delCookie(const std::string& key){
    m_cookies.erase(key);
}

// 返回key对应的请求头部/请求参数/请求Cookie是否存在，如果存在可以使用val进行接收
bool HttpRequest::hasHeader(const std::string& key, std::string* val){
    auto it = m_headers.find(key);
    if(it == m_headers.end()){
        return false;
    }
    if(val){
        *val = it->second;
    }
    return true;
}

bool HttpRequest::hasParam(const std::string& key, std::string* val){
    auto it = m_params.find(key);
    if(it == m_params.end()){
        return false;
    }
    if(val){
        *val = it->second;
    }
    return true;
}

bool HttpRequest::hasCookie(const std::string& key, std::string* val){
    auto it = m_cookies.find(key);
    if(it == m_cookies.end()){
        return false;
    }
    if(val){
        *val = it->second;
    }
    return true;
}

// 将内容输出到流中
std::ostream& HttpRequest::dump(std::ostream& os) const {
    //<< http请求报文格式 >>：
    // GET /uri HTTP/1.1        -请求行
    // Host: wwww.sylar.top     -请求头
    // \r\n\r\n                 - (两个换行符)
    // xxx                      -请求内容实体(可以为空)

    // 手动拼接出请求报文
    // 请求行: 方法 + URI + HTTP版本
    //  URI: path + query + fragment
    os << HttpMethodToString(m_method) << " "
       << m_path
       << (m_query.empty() ? "" : "?")
       << m_query
       << (m_fragment.empty() ? "" : "#")
       << m_fragment
       << " HTTP/"
       << ((uint32_t)(m_version >> 4))
       << "."
       << ((uint32_t)(m_version & 0x0f))
       << "\r\n";
    if(!m_websocket){
        os << "connection: " << (m_close ? "close" : "keep-alive") << "\r\n";
    }

    // 请求头
    for(auto& i : m_headers){
        // connection不用重复输出
        if(!m_websocket && strcasecmp(i.first.c_str(), "connection") == 0){
            continue;
        }
        // content-length在内容实体部分输出，这里不重复输出
        if(!m_body.empty() && strcasecmp(i.first.c_str(), "content-length") == 0){
            continue;
        }
        // 输出请求头
        os << i.first << ": " << i.second << "\r\n";
    }

    // 请求内容实体
    if(!m_body.empty()){
        // content-length请求头 + 两个换行 + 请求实体内容
        os << "content-length: " << m_body.size() << "\r\n\r\n"
           << m_body;
    } else {
        os << "\r\n";
    }
    return os;
}

// 将内容输出为字符串
std::string HttpRequest::toString() const {
    std::stringstream ss;
    dump(ss);
    return ss.str();
}

std::shared_ptr<HttpResponse> HttpRequest::createResponse() {
    HttpResponse::ptr rsp(new HttpResponse(getVersion()
                            ,isClose()));
    return rsp;
}


// HttpResponse

// 构造函数
HttpResponse::HttpResponse(uint8_t version, bool close)
    : m_status(HttpStatus::OK)
    , m_version(version)
    , m_close(close)
    , m_websocket(false){
}

// 根据key获取/设置/删除某个响应消息头
std::string HttpResponse::getHeader(const std::string& key, const std::string& def) const {
    auto it = m_headers.find(key);
    return it == m_headers.end() ? def : it->second;
}

void HttpResponse::setHeader(const std::string& key, const std::string& val){
    m_headers[key] = val;
}

void HttpResponse::delHeader(const std::string& key){
    m_headers.erase(key);
}

// 将响应报文输出到流中
std::ostream& HttpResponse::dump(std::ostream& os) const{
    //<< http响应报文格式 >>：
    // HTTP/1.1 200 OK          -状态行
    // Content-Type: text/html  -响应头
    // \r\n\r\n                 - (两个换行符)
    // xxx                      -响应内容实体(可以为空)

    // 手动拼接响应报文
    // 状态行
    os << "HTTP/"
       << ((uint32_t)(m_version >> 4))
       << "."
       << ((uint32_t)(m_version & 0x0f))
       << " "
       << (uint32_t)m_status
       << " "
       << (m_reason.empty() ? HttpStatusToString(m_status) : m_reason)
       << "\r\n";

    // 响应头
    for(auto& i : m_headers){
        if(!m_websocket && strcasecmp(i.first.c_str(), "connection") == 0){
            continue;
        }
        if(!m_body.empty() && strcasecmp(i.first.c_str(), "content-length") == 0){
            continue;
        }
        os << i.first << ": " << i.second << "\r\n";
    }
    // 响应头: cookies
    for(auto& i : m_cookies){
        os << "Set-Cookie: " << i << "\r\n";
    }
    if(!m_websocket){
        os << "connection: " << (m_close ? "close" : "keep-alive") << "\r\n";
    }

    // 响应实体
    if(!m_body.empty()){
        os << "content-length: " << m_body.size() << "\r\n\r\n"
           << m_body;
    } else {
        os << "\r\n";
    }

    return os;
}

// 返回响应报文字符串
std::string HttpResponse::toString() const{
    std::stringstream ss;
    dump(ss);
    return ss.str();
}


// 流式输出HttpRequest
std::ostream& operator<<(std::ostream& os, const HttpRequest& req){
    return req.dump(os);
}

// 流式输出HttpResponse
std::ostream& operator<<(std::ostream& os, const HttpResponse& rsp){
    return rsp.dump(os);
}


}
}