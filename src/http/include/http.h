#pragma once

#include <memory>
#include <string>
#include <vector>
#include <map>
#include <boost/lexical_cast.hpp>
#include <stdint.h>
#include <iostream>


namespace sylar{
namespace http{


/* Status Codes */
#define HTTP_STATUS_MAP(XX)                                                 \
  XX(100, CONTINUE,                        Continue)                        \
  XX(101, SWITCHING_PROTOCOLS,             Switching Protocols)             \
  XX(102, PROCESSING,                      Processing)                      \
  XX(200, OK,                              OK)                              \
  XX(201, CREATED,                         Created)                         \
  XX(202, ACCEPTED,                        Accepted)                        \
  XX(203, NON_AUTHORITATIVE_INFORMATION,   Non-Authoritative Information)   \
  XX(204, NO_CONTENT,                      No Content)                      \
  XX(205, RESET_CONTENT,                   Reset Content)                   \
  XX(206, PARTIAL_CONTENT,                 Partial Content)                 \
  XX(207, MULTI_STATUS,                    Multi-Status)                    \
  XX(208, ALREADY_REPORTED,                Already Reported)                \
  XX(226, IM_USED,                         IM Used)                         \
  XX(300, MULTIPLE_CHOICES,                Multiple Choices)                \
  XX(301, MOVED_PERMANENTLY,               Moved Permanently)               \
  XX(302, FOUND,                           Found)                           \
  XX(303, SEE_OTHER,                       See Other)                       \
  XX(304, NOT_MODIFIED,                    Not Modified)                    \
  XX(305, USE_PROXY,                       Use Proxy)                       \
  XX(307, TEMPORARY_REDIRECT,              Temporary Redirect)              \
  XX(308, PERMANENT_REDIRECT,              Permanent Redirect)              \
  XX(400, BAD_REQUEST,                     Bad Request)                     \
  XX(401, UNAUTHORIZED,                    Unauthorized)                    \
  XX(402, PAYMENT_REQUIRED,                Payment Required)                \
  XX(403, FORBIDDEN,                       Forbidden)                       \
  XX(404, NOT_FOUND,                       Not Found)                       \
  XX(405, METHOD_NOT_ALLOWED,              Method Not Allowed)              \
  XX(406, NOT_ACCEPTABLE,                  Not Acceptable)                  \
  XX(407, PROXY_AUTHENTICATION_REQUIRED,   Proxy Authentication Required)   \
  XX(408, REQUEST_TIMEOUT,                 Request Timeout)                 \
  XX(409, CONFLICT,                        Conflict)                        \
  XX(410, GONE,                            Gone)                            \
  XX(411, LENGTH_REQUIRED,                 Length Required)                 \
  XX(412, PRECONDITION_FAILED,             Precondition Failed)             \
  XX(413, PAYLOAD_TOO_LARGE,               Payload Too Large)               \
  XX(414, URI_TOO_LONG,                    URI Too Long)                    \
  XX(415, UNSUPPORTED_MEDIA_TYPE,          Unsupported Media Type)          \
  XX(416, RANGE_NOT_SATISFIABLE,           Range Not Satisfiable)           \
  XX(417, EXPECTATION_FAILED,              Expectation Failed)              \
  XX(421, MISDIRECTED_REQUEST,             Misdirected Request)             \
  XX(422, UNPROCESSABLE_ENTITY,            Unprocessable Entity)            \
  XX(423, LOCKED,                          Locked)                          \
  XX(424, FAILED_DEPENDENCY,               Failed Dependency)               \
  XX(426, UPGRADE_REQUIRED,                Upgrade Required)                \
  XX(428, PRECONDITION_REQUIRED,           Precondition Required)           \
  XX(429, TOO_MANY_REQUESTS,               Too Many Requests)               \
  XX(431, REQUEST_HEADER_FIELDS_TOO_LARGE, Request Header Fields Too Large) \
  XX(451, UNAVAILABLE_FOR_LEGAL_REASONS,   Unavailable For Legal Reasons)   \
  XX(500, INTERNAL_SERVER_ERROR,           Internal Server Error)           \
  XX(501, NOT_IMPLEMENTED,                 Not Implemented)                 \
  XX(502, BAD_GATEWAY,                     Bad Gateway)                     \
  XX(503, SERVICE_UNAVAILABLE,             Service Unavailable)             \
  XX(504, GATEWAY_TIMEOUT,                 Gateway Timeout)                 \
  XX(505, HTTP_VERSION_NOT_SUPPORTED,      HTTP Version Not Supported)      \
  XX(506, VARIANT_ALSO_NEGOTIATES,         Variant Also Negotiates)         \
  XX(507, INSUFFICIENT_STORAGE,            Insufficient Storage)            \
  XX(508, LOOP_DETECTED,                   Loop Detected)                   \
  XX(510, NOT_EXTENDED,                    Not Extended)                    \
  XX(511, NETWORK_AUTHENTICATION_REQUIRED, Network Authentication Required) \


/* Request Methods */
#define HTTP_METHOD_MAP(XX)         \
  XX(0,  DELETE,      DELETE)       \
  XX(1,  GET,         GET)          \
  XX(2,  HEAD,        HEAD)         \
  XX(3,  POST,        POST)         \
  XX(4,  PUT,         PUT)          \
  /* pathological */                \
  XX(5,  CONNECT,     CONNECT)      \
  XX(6,  OPTIONS,     OPTIONS)      \
  XX(7,  TRACE,       TRACE)        \
  /* WebDAV */                      \
  XX(8,  COPY,        COPY)         \
  XX(9,  LOCK,        LOCK)         \
  XX(10, MKCOL,       MKCOL)        \
  XX(11, MOVE,        MOVE)         \
  XX(12, PROPFIND,    PROPFIND)     \
  XX(13, PROPPATCH,   PROPPATCH)    \
  XX(14, SEARCH,      SEARCH)       \
  XX(15, UNLOCK,      UNLOCK)       \
  XX(16, BIND,        BIND)         \
  XX(17, REBIND,      REBIND)       \
  XX(18, UNBIND,      UNBIND)       \
  XX(19, ACL,         ACL)          \
  /* subversion */                  \
  XX(20, REPORT,      REPORT)       \
  XX(21, MKACTIVITY,  MKACTIVITY)   \
  XX(22, CHECKOUT,    CHECKOUT)     \
  XX(23, MERGE,       MERGE)        \
  /* upnp */                        \
  XX(24, MSEARCH,     M-SEARCH)     \
  XX(25, NOTIFY,      NOTIFY)       \
  XX(26, SUBSCRIBE,   SUBSCRIBE)    \
  XX(27, UNSUBSCRIBE, UNSUBSCRIBE)  \
  /* RFC-5789 */                    \
  XX(28, PATCH,       PATCH)        \
  XX(29, PURGE,       PURGE)        \
  /* CalDAV */                      \
  XX(30, MKCALENDAR,  MKCALENDAR)   \
  /* RFC-2068, section 19.6.1.2 */  \
  XX(31, LINK,        LINK)         \
  XX(32, UNLINK,      UNLINK)       \
  /* icecast */                     \
  XX(33, SOURCE,      SOURCE)       \


// Http方法枚举（复用http_parser提供的解析器）
enum class HttpMethod{
#define XX(num, name, string) name = num,
    HTTP_METHOD_MAP(XX)
#undef XX
    INVALID_METHOD
};

// Httpa状态枚举（复用http_parser提供的解析器）
enum class HttpStatus{
#define XX(code, name, string) name = code,
    HTTP_STATUS_MAP(XX)
#undef XX
};

// 将 字符串/字符指针方法名 转换为 Http方法枚举
HttpMethod StringToHttpMethod(const std::string& m);
HttpMethod CharsToHttpMethod(const char* m);

// 将 Http方法枚举/状态枚举 转换为 字符指针方法名
const char* HttpMethodToString(const HttpMethod& m);
const char* HttpStatusToString(const HttpStatus& s);


// 忽略大小写比较的仿函数
struct CaseInsensitiveLess{
    bool operator()(const std::string& lhs, const std::string& rhs) const;
};


// 获取Map中的key值，并转换为对应类型，返回转换是否成功
// m: Map数据结构
// key: 关键字
// val: 保存转换后的值
// def: 默认值，key对应值不存在或转换失败时，val = def
template<typename MapType, typename T>
bool checkGetAs(const MapType& m, const std::string& key, T& val, const T& def = T()){
    auto it = m.find(key);
    if(it == m.end()){
        val = def;
        return false;
    }
    try{
        val = boost::lexical_cast<T>(it->second);
        return true;
    } catch(...) {
        val = def;
    }
    return false;
}

// 获取Map中的key值，并转换为对应类型返回
template<typename MapType, typename T>
T getAs(const MapType& m, const std::string& key, const T& def = T()){
    auto it = m.find(key);
    if(it == m.end()){
        return def;
    }
    try{
        return boost::lexical_cast<T>(it->second);
    } catch(...) {
    }
    return def;
}

class HttpResponse;

// Http请求结构体
class HttpRequest{
public:
    using ptr = std::shared_ptr<HttpRequest>;
    using MapType = std::map<std::string, std::string, CaseInsensitiveLess>;

    // 构造函数
    HttpRequest(uint8_t version = 0x11, bool close = true);

    // 获取/设置 Http方法
    HttpMethod getMethod() const { return m_method; }
    void setMethod(HttpMethod v) { m_method = v; }

    // 获取/设置 版本
    uint8_t getVersion() const { return m_version; }
    void setVersion(uint8_t v){ m_version = v; }

    // 获取/设置 是否自动关闭
    bool isClose() const { return m_close; }
    void setClose(bool v){ m_close = v; }

    // WebSocket
    bool isWebsocket() const { return m_websocket;}
    void setWebsocket(bool v) { m_websocket = v;}

    // 获取/设置 请求路径
    const std::string& getPath() const { return m_path; }
    void setPath(const std::string& v){ m_path = v; }

    // 获取/设置 请求参数
    const std::string& getQuery() const { return m_query; }
    void setQuery(const std::string& v){ m_query = v; }

    // 获取/设置 请求体
    const std::string& getBody() const { return m_body; }
    void setBody(const std::string& v){ m_body = v; }

    //  设置 请求fragment
    void setFragment(const std::string& v){ m_fragment = v; }

    // 获取 请求头部/请求参数/请求Cookie
    const MapType& getHeaders() const { return m_headers; }
    const MapType& getParams() const { return m_params; }
    const MapType& getCookies() const { return m_cookies; }

    // 设置 请求头部/请求参数/请求Cookie
    void setHeaders(const MapType& v){ m_headers = v; }
    void setParams(const MapType& v){ m_params = v; }
    void setCookies(const MapType& v){ m_cookies = v; }

    // 获取key对应的请求头部/请求参数/请求Cookie，如果不存在则返回默认值def
    std::string getHeader(const std::string& key, const std::string& def = "") const;
    std::string getParam(const std::string& key, const std::string& def = "") const;
    std::string getCookie(const std::string& key, const std::string& def = "") const;
    
    // 设置key对应的请求头部/请求参数/请求Cookie
    void setHeader(const std::string& key, const std::string& val);
    void setParam(const std::string& key, const std::string& val);
    void setCookie(const std::string& key, const std::string& val);

    // 删除key对应的请求头部/请求参数/请求Cookie
    void delHeader(const std::string& key);
    void delParam(const std::string& key);
    void delCookie(const std::string& key);

    // 返回key对应的请求头部/请求参数/请求Cookie是否存在，如果存在可以使用val进行接收
    bool hasHeader(const std::string& key, std::string* val = nullptr);
    bool hasParam(const std::string& key, std::string* val = nullptr);
    bool hasCookie(const std::string& key, std::string* val = nullptr);

    // 将请求报文输出到流中
    std::ostream& dump(std::ostream& os) const;

    // 返回请求报文字符串
    std::string toString() const;

    // 创建HttpResponse
    std::shared_ptr<HttpResponse> createResponse();

    // 检查并获取http请求头
    template<typename T>
    bool checkGetHeaderAs(const std::string& key, T& val, const T& def = T()){
        return checkGetAs(m_headers, key, val, def);
    }

    // 获取http请求头
    template<typename T>
    T getHeaderAs(const std::string& key, const T& def = T()){
        return getAs(m_headers, key, def);
    }

    // 检查并获取http请求参数
    template<typename T>
    bool checkGetParamAs(const std::string& key, T& val, const T& def = T()){
        return checkGetAs(m_params, key, val, def);
    }

    // 获取http请求参数
    template<typename T>
    T getParamAs(const std::string& key, const T& def = T()){
        return getAs(m_params, key, def);
    }

    // 检查并获取http请求Cookie
    template<typename T>
    bool checkGetCookieAs(const std::string& key, T& val, const T& def = T()){
        return checkGetAs(m_cookies, key, val, def);
    }

    // 获取http请求Cookie
    template<typename T>
    T getCookieAs(const std::string& key, const T& def = T()){
        return getAs(m_cookies, key, def);
    }

private:
    // Http方法
    HttpMethod m_method;
    // Http版本（0x11: HTTP1.1, 0x10: HTTP1.0）
    uint8_t m_version;
    // 是否自动关闭（不自动关闭 = keep-alive）
    bool m_close;
    // 是否为websocket
    bool m_websocket;
    // 参数解析标志位，0:未解析，1:已解析url参数，2:已解析http消息体中的参数，4:已解析cookies
    uint8_t m_parserParamFlag;

    // 请求的完整url
    std::string m_url;
    // 请求路径
    std::string m_path;
    // 请求参数
    std::string m_query;
    // 请求fragment
    std::string m_fragment;
    // 请求消息体
    std::string m_body;

    // 请求头部MAP
    MapType m_headers;
    // 请求参数MAP
    MapType m_params;
    // 请求Cookie MAP
    MapType m_cookies;
};


// HTTP响应结构体
class HttpResponse{
public:
    using ptr = std::shared_ptr<HttpResponse>;
    using MapType = std::map<std::string, std::string, CaseInsensitiveLess>;

    // 构造函数
    HttpResponse(uint8_t version = 0x11, bool close = true);

    // 获取/设置状态
    HttpStatus getStatus() const { return m_status; }
    void setStatus(HttpStatus v){ m_status = v; }

    // 获取/设置版本
    uint8_t getVersion() const { return m_version; }
    void setVersion(uint8_t v){ m_version = v; }

    // 获取/设置响应消息体
    std::string getBody() const { return m_body; }
    void setBody(const std::string& v){ m_body = v; }

    // 获取/设置原因短语
    std::string getReason() const { return m_reason; }
    void setReason(const std::string& v){ m_reason = v; }

    // 获取/设置响应消息头
    const MapType& getHeaders() const { return m_headers; }
    void setHeaders(const MapType& v){ m_headers = v; }

    // 获取/设置是否自动关闭
    bool isClose() const { return m_close; }
    void setClose(bool v){ m_close = v; }

    // WebSocket
    bool isWebsocket() const { return m_websocket;}
    void setWebsocket(bool v) { m_websocket = v;}

    // 根据key获取/设置/删除某个响应消息头
    std::string getHeader(const std::string& key, const std::string& def = "") const;
    void setHeader(const std::string& key, const std::string& val);
    void delHeader(const std::string& key);

    // 检查并获取响应头
    template<typename T>
    bool checkGetHeaderAs(const std::string& key, T& val, const T& def = T()){
        return checkGetAs(m_headers, key, val, def);
    }

    // 获取响应头
    template<typename T>
    T getHeaderAs(const std::string& key, const T& def = T()){
        return getAs(m_headers, key, def);
    }

    // 将响应报文输出到流中
    std::ostream& dump(std::ostream& os) const;

    // 返回响应报文字符串
    std::string toString() const;

private:
    // 响应状态
    HttpStatus m_status;
    // Http版本（0x11: HTTP1.1, 0x10: HTTP1.0）
    uint8_t m_version;
    // 是否自动关闭（不自动关闭 = keep-alive）
    bool m_close;
    // 是否为websocket
    bool m_websocket;
    
    // 响应消息体
    std::string m_body;
    // 响应原因短语
    std::string m_reason;

    // 响应头部MAP
    MapType m_headers;
    // Cookies
    std::vector<std::string> m_cookies;
};


// 流式输出HttpRequest
std::ostream& operator<<(std::ostream& os, const HttpRequest& req);

// 流式输出HttpResponse
std::ostream& operator<<(std::ostream& os, const HttpResponse& rsp);


}
}