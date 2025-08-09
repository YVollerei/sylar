#include "http_parser.h"
#include "log.h"

static sylar::Logger::ptr g_logger = SYLAR_LOG_NAME("Test");


const char test_request_data[] = "GET / HTTP/1.1\r\n"
                                "Host: www.sylar.top\r\n"
                                "Content-Length: 10\r\n\r\n"
                                "1234567890";


void test_httpRequestParser(){
    sylar::http::HttpRequestParser parser;
    std::string tmp = test_request_data;
    size_t s = parser.execute(&tmp[0], tmp.size());
    
    SYLAR_LOG_INFO(g_logger) << "execute rt=" << s
        << " has_error=" << parser.hasError()
        << " is_finished=" << parser.isFinished()
        << " total=" << tmp.size()
        << " content_length=" << parser.getContentLength();
    tmp.resize(tmp.size() - s);
    // 输出请求行与请求头
    SYLAR_LOG_INFO(g_logger) << '\n' << parser.getData()->toString();
    // 输出请求消息体
    SYLAR_LOG_INFO(g_logger) << "Request Body: " << tmp;
}


const char test_response_data[] = "HTTP/1.1 200 OK\r\n"
        "Date: Tue, 04 Jun 2019 15:43:56 GMT\r\n"
        "Server: Apache\r\n"
        "Last-Modified: Tue, 12 Jan 2010 13:48:00 GMT\r\n"
        "ETag: \"51-47cf7e6ee8400\"\r\n"
        "Accept-Ranges: bytes\r\n"
        "Content-Length: 81\r\n"
        "Cache-Control: max-age=86400\r\n"
        "Expires: Wed, 05 Jun 2019 15:43:56 GMT\r\n"
        "Connection: Close\r\n"
        "Content-Type: text/html\r\n\r\n"
        "<html>\r\n"
        "<meta http-equiv=\"refresh\" content=\"0;url=http://www.baidu.com/\">\r\n"
        "</html>\r\n";

void test_httpResponseParser(){
    sylar::http::HttpResponseParser parser;
    std::string tmp = test_response_data;
    size_t s = parser.execute(&tmp[0], tmp.size(), true);
    SYLAR_LOG_INFO(g_logger) << "execute rt=" << s
        << " has_error=" << parser.hasError()
        << " is_finished=" << parser.isFinished()
        << " total=" << tmp.size()
        << " content_length=" << parser.getContentLength();

    tmp.resize(tmp.size() - s);
    // 输出状态行与响应头
    SYLAR_LOG_INFO(g_logger) << '\n' << parser.getData()->toString();
    // 输出响应消息体
    SYLAR_LOG_INFO(g_logger) << "Response Body: " << tmp;    
}


int main(){
    test_httpRequestParser();
    SYLAR_LOG_INFO(g_logger) << "---------------";
    test_httpResponseParser();

    return 0;
}