#include "http_parser.h"
#include "log.h"
#include "config.h"


static sylar::Logger::ptr g_logger = SYLAR_LOG_NAME("system");


namespace sylar{
namespace http{

// 配置项

// -设置请求报文最大数据量，默认为4k（目的是防止恶意发包）
static sylar::ConfigVar<uint64_t>::ptr g_http_request_buffer_size = 
    sylar::Config::Lookup("http.request.buffer_size"
                , (uint64_t)(4 * 1024), "http request buffer size");

// -设置请求消息体最大数据量，默认为64m
static sylar::ConfigVar<uint64_t>::ptr g_http_request_max_body_size = 
    sylar::Config::Lookup("http.request.max_body_size"
                , (uint64_t)(64 * 1024 * 1024), "http request max body size");

// -设置响应报文最大数据量，默认为4k
static sylar::ConfigVar<uint64_t>::ptr g_http_response_buffer_size = 
    sylar::Config::Lookup("http.response.buffer_size"
                , (uint64_t)(4 * 1024), "http response buffer size");

// -设置响应消息体最大数据量，默认为64m
static sylar::ConfigVar<uint64_t>::ptr g_http_response_max_body_size = 
    sylar::Config::Lookup("http.response.max_body_size"
                , (uint64_t)(64 * 1024 * 1024), "http response max body size");

// 保存配置值的静态变量
static uint64_t s_http_request_buffer_size = 0;
static uint64_t s_http_request_max_body_size = 0;
static uint64_t s_http_response_buffer_size = 0;
static uint64_t s_http_response_max_body_size = 0;

// 获取请求报文最大数据量
uint64_t HttpRequestParser::GetHttpRequestBufferSize(){
    return s_http_request_buffer_size;
}

// 获取请求消息体最大数据量
uint64_t HttpRequestParser::GetHttpRequestMaxBodySize(){
    return s_http_request_max_body_size;
}

// 获取响应报文最大数据量
uint64_t HttpResponseParser::GetHttpResponseBufferSize(){
    return s_http_response_buffer_size;
}

// 获取响应消息体最大数据量
uint64_t HttpResponseParser::GetHttpResponseMaxBodySize(){
    return s_http_response_max_body_size;
}

// 未命名namespace，作用相当于static
namespace {
struct _RequestSizeIniter{
    _RequestSizeIniter(){
        // 初始化配置值
        s_http_request_buffer_size = g_http_request_buffer_size->getValue();
        s_http_request_max_body_size = g_http_request_max_body_size->getValue();
        s_http_response_buffer_size = g_http_response_buffer_size->getValue();
        s_http_response_max_body_size = g_http_response_max_body_size->getValue();

        // 添加配置项回调函数，在配置项发送改变时更新保存配置值的静态变量
        g_http_request_buffer_size->addListener(
            [](const uint64_t& ov, const uint64_t& nv){
                s_http_request_buffer_size = nv;
        });

        g_http_request_max_body_size->addListener(
            [](const uint64_t& ov, const uint64_t& nv){
                s_http_request_max_body_size = nv;
        });
        
        g_http_response_buffer_size->addListener(
            [](const uint64_t& ov, const uint64_t& nv){
                s_http_response_buffer_size = nv;
        });

        g_http_response_max_body_size->addListener(
            [](const uint64_t& ov, const uint64_t& nv){
                s_http_response_max_body_size = nv;
        });
    }
};
// 静态变量的构造函数在main之前调用
static _RequestSizeIniter _init;
}


// HttpRequestParser

// 解析http方法的回调函数
// · data: HttpRequestParser*（this指针）
// · at: http方法字符串
// · length: at字符串长度
void on_request_method(void *data, const char *at, size_t length) {
    HttpRequestParser* parser = static_cast<HttpRequestParser*>(data);
    HttpMethod m = CharsToHttpMethod(at);

    // 非法的http方法，载入WARN日志
    if(m == HttpMethod::INVALID_METHOD){
        SYLAR_LOG_WARN(g_logger) << "invalid http request method: "
            << std::string(at, length);
        // 设置错误号
        parser->setError(1000);
        return;
    }

    // 解析结果存入HttpRequest结构体
    parser->getData()->setMethod(m);
}

// 解析URI的回调函数
// on_request_uri的功能分散到on_request_fragment、on_request_path、on_request_query中
void on_request_uri(void *data, const char *at, size_t length) {
}

// 解析请求fragment的回调函数
void on_request_fragment(void *data, const char *at, size_t length) {
    HttpRequestParser* parser = static_cast<HttpRequestParser*>(data);
    parser->getData()->setFragment(std::string(at, length));
}

// 解析请求path的回调函数
void on_request_path(void *data, const char *at, size_t length) {
    HttpRequestParser* parser = static_cast<HttpRequestParser*>(data);
    parser->getData()->setPath(std::string(at, length));
}

// 解析请求query的回调函数
void on_request_query(void *data, const char *at, size_t length) {
    HttpRequestParser* parser = static_cast<HttpRequestParser*>(data);
    parser->getData()->setQuery(std::string(at, length));
}

// 解析http版本的回调函数
void on_request_version(void *data, const char *at, size_t length) {
    HttpRequestParser* parser = static_cast<HttpRequestParser*>(data);
    uint8_t v = 0;
    if(strncmp(at, "HTTP/1.1", length) == 0){
        v = 0x11;
    } else if(strncmp(at, "HTTP/1,0", length) == 0){
        v = 0x10;
    } else {
        // 只支持1.1和1.0，载入WARN日志
        SYLAR_LOG_WARN(g_logger) << "invaild http request version: "
            << std::string(at, length);
        parser->setError(1001);
        return;
    }
    parser->getData()->setVersion(v);
}

void on_request_header_done(void *data, const char *at, size_t length) {
}

// 解析请求头部的回调函数
// · field: 请求头部名
// · value: 请求头的值
void on_request_http_field(void *data, const char *field, size_t flen, const char *value, size_t vlen) {
    HttpRequestParser* parser = static_cast<HttpRequestParser*>(data);

    if(flen == 0){
        // 请求头为空
        SYLAR_LOG_WARN(g_logger) << "invaild http request field length: "
            << std::string(field, flen);
        // parser->setError(1002);
        return;
    }
    parser->getData()->setHeader(std::string(field, flen),
                                 std::string(value, vlen));
}

HttpRequestParser::HttpRequestParser()
    :m_error(0) {
    // 重置HttpRequest结构体与http_parser
    m_data.reset(new sylar::http::HttpRequest);
    http_parser_init(&m_parser);

    // 设置http_parser的回调函数
    m_parser.request_method = on_request_method;
    m_parser.request_uri = on_request_uri;
    m_parser.fragment = on_request_fragment;
    m_parser.request_path = on_request_path;
    m_parser.query_string = on_request_query;
    m_parser.http_version = on_request_version;
    m_parser.header_done = on_request_header_done;
    m_parser.http_field = on_request_http_field;

    // 设置http_parser的data指针指向this
    m_parser.data = this;
}


// 封装http_parser_execute
// · data: 缓存的待解析数据
// · len: 待解析数据的长度
size_t HttpRequestParser::execute(char* data, size_t len) {
    // offset: 实际解析的数据大小
    size_t offset = http_parser_execute(&m_parser, data, len, 0);
    // 将解析完成的数据从data中移走
    memmove(data, data + offset, len - offset);
    return offset;
}

// 封装http_parser_finish
int HttpRequestParser::isFinished() {
    return http_parser_finish(&m_parser);
}

// 结合自定义error，http_parser_has_error
int HttpRequestParser::hasError() {
    return m_error || http_parser_has_error(&m_parser); 
}

// 获取消息体长度
uint64_t HttpRequestParser::getContentLength(){
    return m_data->getHeaderAs<uint64_t>("content-length", 0);
}


// HttpResponseParser

// 解析响应原因短语的回调函数
void on_response_reason(void *data, const char *at, size_t length) {
    HttpResponseParser* parser = static_cast<HttpResponseParser*>(data);
    parser->getData()->setReason(std::string(at, length));
}

// 解析响应状态的回调函数
void on_response_status(void *data, const char *at, size_t length) {
    HttpResponseParser* parser = static_cast<HttpResponseParser*>(data);
    HttpStatus status = (HttpStatus)(atoi(at));
    parser->getData()->setStatus(status);
}

void on_response_chunk(void *data, const char *at, size_t length) {
}

// 解析http版本的回调函数
void on_response_version(void *data, const char *at, size_t length) {
    HttpResponseParser* parser = static_cast<HttpResponseParser*>(data);
    uint8_t v = 0;
    if(strncmp(at, "HTTP/1.1", length) == 0){
        v = 0x11;
    } else if(strncmp(at, "HTTP/1,0", length) == 0){
        v = 0x10;
    } else {
        // 只支持1.1和1.0，载入WARN日志
        SYLAR_LOG_WARN(g_logger) << "invaild http request version: "
            << std::string(at, length);
        parser->setError(1001);
        return;
    }
    parser->getData()->setVersion(v);
}

void on_response_header_done(void *data, const char *at, size_t length) {
}

void on_response_last_chunk(void *data, const char *at, size_t length) {
}

// 解析响应头部的回调函数
void on_response_http_field(void *data, const char *field, size_t flen, const char *value, size_t vlen) {
    HttpResponseParser* parser = static_cast<HttpResponseParser*>(data);
    if(flen == 0){
        SYLAR_LOG_WARN(g_logger) << "invalid http response field length == 0";
        // parser->setError(1002);
        return;
    }
    // SYLAR_LOG_DEBUG(g_logger) << "on_response_http_field setHeader: " << std::string(field, flen);
    parser->getData()->setHeader(std::string(field, flen),
                                 std::string(value, vlen));
}

HttpResponseParser::HttpResponseParser()
    :m_error(0) {
    // 重置 HttpResponse结构体 和 httpclient_parser
    m_data.reset(new sylar::http::HttpResponse);
    httpclient_parser_init(&m_parser);

    // 设置回调函数
    m_parser.reason_phrase = on_response_reason;
    m_parser.status_code = on_response_status;
    m_parser.chunk_size = on_response_chunk;
    m_parser.http_version = on_response_version;
    m_parser.header_done = on_response_header_done;
    m_parser.last_chunk = on_response_last_chunk;
    m_parser.http_field = on_response_http_field;

    // httpclient_parser的data指针设置为this
    m_parser.data = this;
}

size_t HttpResponseParser::execute(char* data, size_t len, bool chunck) {
    if(chunck){
        httpclient_parser_init(&m_parser);
    }
    size_t offset = httpclient_parser_execute(&m_parser, data, len, 0);
    memmove(data, data + offset, (len - offset));
    return offset;
}

int HttpResponseParser::isFinished() {
    return httpclient_parser_finish(&m_parser);
}

int HttpResponseParser::hasError() {
    return m_error || httpclient_parser_has_error(&m_parser);
}

// 获取消息体长度
uint64_t HttpResponseParser::getContentLength(){
    return m_data->getHeaderAs<uint64_t>("content-length", 0);
}




}
}