#pragma once


#include "http.h"
#include "socket_stream.h"
#include "uri.h"
#include "mutex.h"
#include <memory>
#include <list>
#include <atomic>


namespace sylar{
namespace http{

// Http响应结果
struct HttpResult{
    using ptr = std::shared_ptr<HttpResult>;

    // 结果状态
    enum class Status{
        // 正常
        OK = 0,
        // 非法URL
        INVALID_URL = 1,
        // 无法解析HOST
        INVALID_HOST = 2,
        // 连接失败
        CONNECT_FAIL = 3,
        // 连接被对端关闭
        SEND_CLOSE_BY_PEER = 4,
        // 发送请求产生Socket错误
        SEND_SOCKET_ERROR = 5,
        // 超时
        TIMEOUT = 6,
        // 创建Socket失败
        CREATE_SOCKET_ERROR = 7,
        // 从连接池中取连接失败
        POOL_GET_CONNECTION = 8,
        // 无效的连接
        POOL_INVALID_CONNECTION = 9,
        // 无效状态
        INVALID = 50,
    };

    // 构造函数
    HttpResult(sylar::http::HttpResult::Status _result, HttpResponse::ptr _response
             , const std::string& _description)
        : result(_result)
        , response(_response)
        , description(_description) {}

    // 转换为字符串
    std::string toString() const;
        
        
    // 结果状态
    Status result;
    // Http响应结构体
    HttpResponse::ptr  response;
    // 结果描述
    std::string description;

};

class HttpConnectionPool;

// Http客户端连接类
class HttpConnection: public SocketStream{
friend class HttpConnectionPool;
public:
    using ptr = std::shared_ptr<HttpConnection>;

    // 构造函数
    HttpConnection(Socket::ptr sock, bool ownner = true);

    // 接收Http响应
    HttpResponse::ptr recvResponse();

    // 发送Http请求
    int sendRequest(HttpRequest::ptr req);

    // 发送Http请求(URI字符串)
    static HttpResult::ptr DoRequest(HttpMethod method
                                   , const std::string& uri
                                   , uint64_t timeout_ms
                                   , std::map<std::string, std::string> header = {}
                                   , const std::string& body = "");

    // 发送Http请求(URI类)
    static HttpResult::ptr DoRequest(HttpMethod method
                                   , Uri::ptr uri
                                   , uint64_t timeout_ms
                                   , std::map<std::string, std::string> header = {}
                                   , const std::string& body = "");

    // 发送Http请求(HttpRequst类、URI类)
    static HttpResult::ptr DoRequest(HttpRequest::ptr req
                                   , Uri::ptr uri
                                   , uint64_t timeout_ms);

    // 发送GET请求
    static HttpResult::ptr DoGet(const std::string& uri
                            , uint64_t timeout_ms
                            , std::map<std::string, std::string> header = {}
                            , const std::string& body = "");

    static HttpResult::ptr DoGet(Uri::ptr uri
                            , uint64_t timeout_ms
                            , std::map<std::string, std::string> header = {}
                            , const std::string& body = "");

    // 发送Post请求
    static HttpResult::ptr DoPost(const std::string& uri
                            , uint64_t timeout_ms
                            , std::map<std::string, std::string> header = {}
                            , const std::string& body = "");

    static HttpResult::ptr DoPost(Uri::ptr uri
                            , uint64_t timeout_ms
                            , std::map<std::string, std::string> header = {}
                            , const std::string& body = "");

private:
    // 用于连接池管理的两个数据成员
    uint64_t m_createTime = 0;
    uint64_t m_request = 0; 
};


// Http连接池
class HttpConnectionPool{
public:
    using ptr = std::shared_ptr<HttpConnectionPool>;
    using MutexType = sylar::Mutex;

    // 构造函数
    HttpConnectionPool(const std::string& host
                     , const std::string& vhost
                     , uint32_t port
                     , uint32_t max_size
                     , uint32_t max_alive_time
                     , uint32_t max_request);

    // 获取连接
    HttpConnection::ptr getConnection();

    // 发送Http请求(URI字符串)
    HttpResult::ptr doRequest(HttpMethod method
                            , const std::string& url
                            , uint64_t timeout_ms
                            , std::map<std::string, std::string> header = {}
                            , const std::string& body = "");

    // 发送Http请求(URI类)
    HttpResult::ptr doRequest(HttpMethod method
                            , Uri::ptr url
                            , uint64_t timeout_ms
                            , std::map<std::string, std::string> header = {}
                            , const std::string& body = "");

    // 发送Http请求(HttpRequst类、URI类)
    HttpResult::ptr doRequest(HttpRequest::ptr req
                            , uint64_t timeout_ms);

    // 发送GET请求
    HttpResult::ptr doGet(const std::string& url
                        , uint64_t timeout_ms
                        , std::map<std::string, std::string> header = {}
                        , const std::string& body = "");

    HttpResult::ptr doGet(Uri::ptr url
                        , uint64_t timeout_ms
                        , std::map<std::string, std::string> header = {}
                        , const std::string& body = "");

    // 发送Post请求
    HttpResult::ptr doPost(const std::string& url
                         , uint64_t timeout_ms
                         , std::map<std::string, std::string> header = {}
                         , const std::string& body = "");

    HttpResult::ptr doPost(Uri::ptr url
                         , uint64_t timeout_ms
                         , std::map<std::string, std::string> header = {}
                         , const std::string& body = "");

private:
    // 智能指针的析构函数
    static void ReleasePtr(HttpConnection* ptr, HttpConnectionPool* pool);

private:
    // host，每个连接池对应一个host
    std::string m_host;
    // 虚拟主机（一个host可以对应多个vhost）
    std::string m_vhost;
    // 端口
    uint32_t m_port;
    // 最大连接数
    uint32_t m_maxSize;

    // 两种管理策略（参考nginx）
    // 1.连接的最长保持连接时间
    uint32_t m_maxAliveTime;
    // 2.连接的最大请求数
    uint32_t m_maxRequest;

    // Mutex
    MutexType m_mutex;
    // 连接池
    std::list<HttpConnection*> m_conns;
    // 当前总连接数
    std::atomic<uint32_t> m_total = {0};
};





}
}