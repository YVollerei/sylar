#pragma once

#include "mongrel/http11_parser.h"
#include "mongrel/httpclient_parser.h"
#include "http.h"
#include <memory>


namespace sylar{
namespace http{


// Http请求解析类
class HttpRequestParser {
public:
    using ptr = std::shared_ptr<HttpRequestParser>;

    // 构造函数
    HttpRequestParser();

    // 解析http协议，返回实际解析的长度，并将已解析的数据从data中移除
    // · data: 协议文本 
    // · len: 协议文本长度
    size_t execute(char* data, size_t len);

    // 是否解析完成
    int isFinished();

    // 是否有错误
    int hasError(); 

    // 返回HttpRequest结构体
    HttpRequest::ptr getData() const { return m_data; }

    // 设置错误
    void setError(int v) { m_error = v; }

    // 获取消息体长度
    uint64_t getContentLength();

    // 获取请求报文最大数据量
    static uint64_t GetHttpRequestBufferSize();

    // 获取请求消息体最大数据量
    static uint64_t GetHttpRequestMaxBodySize();


private:
    // http_parser
    http_parser m_parser;
    // HttpRequest结构体
    HttpRequest::ptr m_data;
    // 错误码
    // 1000: invalid method
    // 1001: invalid version
    // 1002: invalid field
    int m_error;
};

// Http响应解析类
class HttpResponseParser{
public:
    using ptr = std::shared_ptr<HttpResponseParser>;

    // 构造函数
    HttpResponseParser();

    // 解析http协议，返回实际解析的长度，并将已解析的数据从data中移除
    // · data: 协议数据
    // · len: 协议数据长度
    // · chunck: 是否在解析chunck
    size_t execute(char* data, size_t len, bool chunck);

    // 是否解析完成
    int isFinished();

    // 是否有错误
    int hasError(); 

    // 返回HttpResponse结构体
    HttpResponse::ptr getData() const { return m_data; }

    // 设置错误
    void setError(int v) { m_error = v; }

    // 获取消息体长度
    uint64_t getContentLength();

    // 获取响应报文最大数据量
    static uint64_t GetHttpResponseBufferSize();

    // 获取响应消息体最大数据量
    static uint64_t GetHttpResponseMaxBodySize();

    // 获取parser
    const httpclient_parser& getParser() const { return m_parser; }

private:
    // http_parser
    httpclient_parser m_parser;
    // HttpRequest结构体
    HttpResponse::ptr m_data;
    // 错误码
    /// 1001: invalid version
    /// 1002: invalid field
    int m_error;
};



}
}