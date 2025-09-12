#include "http_connection.h"
#include "http_parser.h"
#include "log.h"


static sylar::Logger::ptr g_logger = SYLAR_LOG_NAME("system");


namespace sylar{
namespace http{


std::string HttpResult::toString() const {
    std::stringstream ss;
    ss << "[HttpResult result=" << (int)result
       << " description=" << description
       << " response=" << (response ? "\n" + response->toString() : "nullptr")
       << "]";
    return ss.str();
}


// 构造函数
HttpConnection::HttpConnection(Socket::ptr sock, bool ownner)
    : SocketStream(sock, ownner)
    , m_createTime(sylar::GetCurrentMs()) {
}

// 接收Http响应
HttpResponse::ptr HttpConnection::recvResponse(){
    HttpResponseParser::ptr parser(new HttpResponseParser);

    // 缓冲区大小为请求报文（不包括消息体）的最大数据量（默认4k）
    uint64_t buff_size = HttpResponseParser::GetHttpResponseBufferSize();

    // 智能指针管理buffer
    // buff_size + 1是为了适应rl外部库，算上字符串末尾的'\0'
    std::shared_ptr<char> buffer(new char[buff_size + 1], [](char* ptr){
        delete[] ptr;
    });
    char* data = buffer.get();

    // · 解析请求行与请求头
    // offset表示缓冲区中已读取但还未解析的数据量大小
    int offset = 0;
    do{
        // 读取报文
        // len表示缓冲区中所有数据量的大小（包括还未解析的）
        int len = read(data + offset, buff_size - offset);
        if(len < 0){
            close();
            return nullptr;
        }
        // 更新len: 本次新读入的 + 上次未解析完的
        len += offset;
        data[len] = '\0';   // 适应外部库，下面同理

        // 解析报文（execute后已经解析完成的数据会从data中移除）
        size_t nparse = parser->execute(data, len, false);
        if(parser->hasError()){
            close();
            return nullptr;
        }
        offset = len - nparse;

        if(offset == (int)buff_size){
            // 未解析的数据占满了缓冲区
            close();
            return nullptr;
        }

    } while(!parser->isFinished());

    auto& client_parser = parser->getParser();
    std::string body;

    if(client_parser.chunked){
        // 如果为chunk（分块传输）
        SYLAR_LOG_DEBUG(g_logger) << "do chunk";
        // len设置为剩余未解析的数据长度
        int len = offset;
        do{
            bool end = false;       // 是否结束过一轮解析
            // 解析响应
            do{
                // 如果一轮结束后待解析数据为空但解析未完成，则重新读入待解析数据
                if(end || len == 0){
                    int rt = read(data + len, buff_size - len);
                    if(rt <= 0){
                        close();
                        return nullptr;
                    }
                    len += rt;
                }

                data[len] = '\0';
                // 执行解析
                size_t nparse = parser->execute(data, len, true);
                if(parser->hasError()){
                    close();
                    return nullptr;
                }
                len -= nparse;

                if(len == (int)buff_size){
                    close();
                    return nullptr;
                }
                // 设置完成过一轮解析
                end = true;

                // 解析完成后退出循环
            } while(!parser->isFinished());
            
            // 将解析完的数据保存到body string中
            SYLAR_LOG_DEBUG(g_logger) << "chunk parse end, content_len=" << client_parser.content_len;
            if(client_parser.content_len + 2 <= len){
                // content_length中记录的数据量小于len记录的未解析数据量，将content_length长度的数据全部读入body
                body.append(data, client_parser.content_len);
                // 将读取完的数据移出data，剩余数据前移（+2是因为算上了\r\n）
                memmove(data, data + client_parser.content_len + 2,
                        len - client_parser.content_len - 2);
                len -= client_parser.content_len + 2;
            } else {
                // content_length中记录的数据量大于len记录的未解析数据量，说明body内容还没读取完（body内容分块传输）
                body.append(data, len);
                int left = client_parser.content_len - len + 2;
                // 再次读取body
                while(left > 0){
                    int rt = read(data, left > (int)buff_size ? (int)buff_size : left);
                    if(rt <= 0){
                        close();
                        return nullptr;
                    }
                    body.append(data, rt);
                    left -= rt;
                }
                body.resize(body.size() - 2);
                len = 0;
            }

            // 所有chunk都处理完成才退出循环
        } while(!client_parser.chunks_done);

    } else{ 
        // · 解析响应消息体，这条分支与HttpSession中的解析请求消息体类似
        int64_t length = parser->getContentLength();
        if(length > 0){
            body.resize(length);

            if(length >= offset){
                memcpy(&body[0], data, offset);
                // 将data中offset后面的数据读取出来
                if(readFixSize(&body[offset], length - offset)){
                    close();
                    return nullptr;
                }
            } else {
                memcpy(&body[0], data, length);
            }
        }
    }

    // 设置body
    if(!body.empty()){
        parser->getData()->setBody(body);
    }

    return parser->getData();
}

// 发送Http请求
int HttpConnection::sendRequest(HttpRequest::ptr req){
    std::stringstream ss;
    ss << *req;
    std::string data = ss.str();
    return writeFixSize((void*)data.c_str(), data.size());
}


// 发送Http请求(URI字符串)
HttpResult::ptr HttpConnection::DoRequest(HttpMethod method
                                , const std::string& uri
                                , uint64_t timeout_ms
                                , std::map<std::string, std::string> header
                                , const std::string& body){
    // 将请求封装为HttpRequest类，再调用DoRequest重载版本
    Uri::ptr curi = Uri::Create(uri);
    if(!curi){
        return std::make_shared<HttpResult>(HttpResult::Status::INVALID_URL
                                          , nullptr, "invalid url: " + uri);
    }
    return DoRequest(method, curi, timeout_ms, header, body);
}

// 发送Http请求(URI类)
HttpResult::ptr HttpConnection::DoRequest(HttpMethod method
                                , Uri::ptr uri
                                , uint64_t timeout_ms
                                , std::map<std::string, std::string> header
                                , const std::string& body){
    HttpRequest::ptr req = std::make_shared<HttpRequest>();

    // 设置请求属性
    req->setMethod(method);
    req->setPath(uri->getPath());
    req->setQuery(uri->getQuery());
    req->setFragment(uri->getFragment());

    // 设置请求头
    bool has_host = false;
    for(auto& i : header){
        if(strcasecmp(i.first.c_str(), "connection") == 0){
            if(strcasecmp(i.second.c_str(), "keep-alive") == 0){
                req->setClose(false);
            }
            continue;
        }
        if(strcasecmp(i.first.c_str(), "host") == 0){
            // 只设置一次host
            has_host = !i.second.empty();
        }

        req->setHeader(i.first, i.second);
    }
    if(!has_host){
        // 如果header中没有host，就从uri中获取host
        req->setHeader("Host", uri->getHost());
    }

    // 设置消息体
    req->setBody(body);

    return DoRequest(req, uri, timeout_ms);
}

// 发送Http请求(HttpRequst类、URI类)
HttpResult::ptr HttpConnection::DoRequest(HttpRequest::ptr req
                                , Uri::ptr uri
                                , uint64_t timeout_ms){
    // 获取Address
    Address::ptr addr = uri->createAddress();
    if(!addr){
        return std::make_shared<HttpResult>(HttpResult::Status::INVALID_HOST
                                          , nullptr, "invalid host: " + uri->getHost());
    }

    // 创建Socket
    Socket::ptr sock = Socket::CreateTCP(addr);
    if(!sock){
        return std::make_shared<HttpResult>(HttpResult::Status::CREATE_SOCKET_ERROR
                                          , nullptr, "create socket(" + addr->toString() + ") error," 
                                          + " errno=" + std::to_string(errno) + " errstr=" + strerror(errno));
    }

    // connect
    if(!sock->connect(addr)){
        return std::make_shared<HttpResult>(HttpResult::Status::CONNECT_FAIL
                                          , nullptr, "connect fail: " + addr->toString());
    }
    sock->setRecvTimeout(timeout_ms);

    // 创建一个HttpConnection类指针用于管理连接
    HttpConnection::ptr conn = std::make_shared<HttpConnection>(sock);

    // sendRequest
    int rt = conn->sendRequest(req);
    if(rt == 0){
        // 远端关闭
        return std::make_shared<HttpResult>(HttpResult::Status::SEND_CLOSE_BY_PEER
                                         , nullptr, "send request closed by peer: " + sock->getRemoteAddress()->toString());
    } else if(rt < 0){
        // send失败
        return std::make_shared<HttpResult>(HttpResult::Status::SEND_SOCKET_ERROR
                                         , nullptr, "send request socket error, errno=" + std::to_string(errno) + " errstr=" + strerror(errno));
    }

    SYLAR_LOG_DEBUG(g_logger) << "send request success, request: \n" << req->toString();

    // recvResponse
    auto rsp = conn->recvResponse();
    if(!rsp){
        // 响应接收失败都认为是超时导致的
        return std::make_shared<HttpResult>(HttpResult::Status::TIMEOUT
                                         , nullptr, "recv response timeout: " + addr->toString()
                                         + " timeout_ms:" + std::to_string(timeout_ms));
    }

    // 请求操作成功，返回HttpResult
    return std::make_shared<HttpResult>(HttpResult::Status::OK, rsp, "ok");
}

// 发送GET请求
HttpResult::ptr HttpConnection::DoGet(const std::string& uri
                        , uint64_t timeout_ms
                        , std::map<std::string, std::string> header
                        , const std::string& body){
    Uri::ptr curi = Uri::Create(uri);
    if(!curi){
        return std::make_shared<HttpResult>(HttpResult::Status::INVALID_URL
                                          , nullptr, "invalid url: " + uri);
    }
    return DoRequest(HttpMethod::GET, curi, timeout_ms, header, body);
}

HttpResult::ptr HttpConnection::DoGet(Uri::ptr uri
                        , uint64_t timeout_ms
                        , std::map<std::string, std::string> header
                        , const std::string& body){
    return DoRequest(HttpMethod::GET, uri, timeout_ms, header, body);
}

// 发送Post请求
HttpResult::ptr HttpConnection::DoPost(const std::string& uri
                        , uint64_t timeout_ms
                        , std::map<std::string, std::string> header
                        , const std::string& body){
    Uri::ptr curi = Uri::Create(uri);
    if(!curi){
        return std::make_shared<HttpResult>(HttpResult::Status::INVALID_URL
                                          , nullptr, "invalid url: " + uri);
    }
    return DoRequest(HttpMethod::POST, curi, timeout_ms, header, body);
}

HttpResult::ptr HttpConnection::DoPost(Uri::ptr uri
                        , uint64_t timeout_ms
                        , std::map<std::string, std::string> header
                        , const std::string& body){
    return DoRequest(HttpMethod::POST, uri, timeout_ms, header, body);
}





// 构造函数
HttpConnectionPool::HttpConnectionPool(const std::string& host
                    , const std::string& vhost
                    , uint32_t port
                    , uint32_t max_size
                    , uint32_t max_alive_time
                    , uint32_t max_request)
    : m_host(host)
    , m_vhost(vhost)
    , m_port(port)
    , m_maxSize(max_size)
    , m_maxAliveTime(max_alive_time)
    , m_maxRequest(max_request){
}

// 获取连接
HttpConnection::ptr HttpConnectionPool::getConnection(){
    uint64_t now_ms = sylar::GetCurrentMs();
    std::vector<HttpConnection*> invalid_conns;
    HttpConnection* ptr = nullptr;

    MutexType::Lock lock(m_mutex);
    while(!m_conns.empty()){
        // 从连接池中pop出一个连接
        auto conn = *m_conns.begin();
        m_conns.pop_front();

        // 判断取出的连接是否有效（处于连接状态）
        if(!conn->isConnected()){
            // 记录无效连接
            invalid_conns.push_back(conn);
            continue;
        }

        // 判断连接是否超时
        if(conn->m_createTime + m_maxAliveTime >= now_ms){
            invalid_conns.push_back(conn);
            continue;     
        }

        ptr = conn;
        break;
    }
    lock.unlock();

    // 统一移除无效连接
    for(auto& i : invalid_conns){
        delete i;
    }
    m_total -= invalid_conns.size();

    // 如果没有有效连接，就创建一个
    if(!ptr){
        IPAddress::ptr addr = Address::LookupAnyIPAddress(m_host);
        if(!addr){
            SYLAR_LOG_ERROR(g_logger) << "get addr fail: " << m_host;
            return nullptr;
        }
        addr->setPort(m_port);

        Socket::ptr sock = Socket::CreateTCP(addr);
        if(!sock){
            SYLAR_LOG_ERROR(g_logger) << "create sock fail: " << *addr;
            return nullptr;
        }

        if(sock->connect(addr)){
            SYLAR_LOG_ERROR(g_logger) << "sock connect fail: " << *addr;
            return nullptr;
        }

        ptr = new HttpConnection(sock);
        ++m_total;
    }

    return HttpConnection::ptr(ptr, std::bind(&HttpConnectionPool::ReleasePtr, std::placeholders::_1, this));
}

// 发送Http请求(URI字符串)
HttpResult::ptr HttpConnectionPool::doRequest(HttpMethod method
                        , const std::string& url
                        , uint64_t timeout_ms
                        , std::map<std::string, std::string> header
                        , const std::string& body){
    // 封装HttprRequest类，再调用doRequest重载版本(逻辑和HttpConnection::DoRequest类似)
    HttpRequest::ptr req = std::make_shared<HttpRequest>();
    
    // Path中也包括Query和Fragment
    req->setPath(url);
    req->setMethod(method);

    // 连接池中连接默认不关闭
    req->setClose(false);

    // 设置请求头
    bool has_host = false;
    for(auto& i : header){
        if(strcasecmp(i.first.c_str(), "connection") == 0){
            if(strcasecmp(i.second.c_str(), "keep-alive") == 0){
                req->setClose(false);
            }
            continue;
        }
        if(strcasecmp(i.first.c_str(), "host") == 0){
            // 只设置一次host
            has_host = !i.second.empty();
        }
        req->setHeader(i.first, i.second);
    }
    if(!has_host){
        // 设置host（优先使用vhost）
        if(m_vhost.empty()){
            req->setHeader("Host", m_host);
        } else {
            req->setHeader("Host", m_vhost);
        }
    }

    // 设置消息体
    req->setBody(body);

    return doRequest(req, timeout_ms);
}

// 发送Http请求(URI类)
HttpResult::ptr HttpConnectionPool::doRequest(HttpMethod method
                        , Uri::ptr url
                        , uint64_t timeout_ms
                        , std::map<std::string, std::string> header
                        , const std::string& body){
    std::stringstream ss;
    // -由于连接池的Host确定，这里只需要拼接uri中除host外的部分
    ss << url->getPath()
       << (url->getQuery().empty() ? "" : "?")
       << url->getQuery()
       << (url->getFragment().empty() ? "" : "#")
       << url->getFragment();
    return doRequest(method, ss.str(), timeout_ms, header, body);
}

// 发送Http请求(HttpRequst类、URI类)
HttpResult::ptr HttpConnectionPool::doRequest(HttpRequest::ptr req
                        , uint64_t timeout_ms){
    // 从连接池中取出连接
    auto conn = getConnection();
    if(!conn){
        return std::make_shared<HttpResult>(HttpResult::Status::POOL_GET_CONNECTION
                        , nullptr, "pool host: " + m_host + " port:" + std::to_string(m_port));
    }

    // 以下逻辑与HttpConnection::DoRequest类似
    auto sock = conn->getSocket();
    if(!sock){
        return std::make_shared<HttpResult>(HttpResult::Status::POOL_INVALID_CONNECTION
                        , nullptr, "pool host: " + m_host + " port:" + std::to_string(m_port));
    }
    sock->setRecvTimeout(timeout_ms);

    // sendRequest
    int rt = conn->sendRequest(req);
    if(rt == 0){
        // 远端关闭
        return std::make_shared<HttpResult>(HttpResult::Status::SEND_CLOSE_BY_PEER
                                         , nullptr, "send request closed by peer: " + sock->getRemoteAddress()->toString());
    } else if(rt < 0){
        // send失败
        return std::make_shared<HttpResult>(HttpResult::Status::SEND_SOCKET_ERROR
                                         , nullptr, "send request socket error, errno=" + std::to_string(errno) + " errstr=" + strerror(errno));
    }
    SYLAR_LOG_DEBUG(g_logger) << "send request success, request: \n" << req->toString();

    // recvResponse
    auto rsp = conn->recvResponse();
    if(!rsp){
        // 响应接收失败都认为是超时导致的
        return std::make_shared<HttpResult>(HttpResult::Status::TIMEOUT
                                         , nullptr, "recv response timeout: " + sock->getRemoteAddress()->toString()
                                         + " timeout_ms:" + std::to_string(timeout_ms));
    }

    // 请求操作成功，返回HttpResult
    return std::make_shared<HttpResult>(HttpResult::Status::OK, rsp, "ok");
}

// 发送GET请求
HttpResult::ptr HttpConnectionPool::doGet(const std::string& url
                    , uint64_t timeout_ms
                    , std::map<std::string, std::string> header
                    , const std::string& body){
    return doRequest(HttpMethod::GET, url, timeout_ms, header, body);
}

HttpResult::ptr HttpConnectionPool::doGet(Uri::ptr url
                    , uint64_t timeout_ms
                    , std::map<std::string, std::string> header
                    , const std::string& body){
    return doRequest(HttpMethod::GET, url, timeout_ms, header, body);
}

// 发送Post请求
HttpResult::ptr HttpConnectionPool::doPost(const std::string& url
                        , uint64_t timeout_ms
                        , std::map<std::string, std::string> header
                        , const std::string& body){
    return doRequest(HttpMethod::POST, url, timeout_ms, header, body);
}

HttpResult::ptr HttpConnectionPool::doPost(Uri::ptr url
                        , uint64_t timeout_ms
                        , std::map<std::string, std::string> header
                        , const std::string& body){
    return doRequest(HttpMethod::POST, url, timeout_ms, header, body);
}

// 智能指针删除器，所有使用getConnection获取的连接在析构时都会调用此函数
void HttpConnectionPool::ReleasePtr(HttpConnection* ptr, HttpConnectionPool* pool){
    // 连接释放时，将连接的请求次数+1
    ++(ptr->m_request);

    // 连接无效/超时/请求数量过多时，移除连接
    if(!ptr->isConnected()
            || ((ptr->m_createTime + pool->m_maxAliveTime) >= sylar::GetCurrentMs())
            || (ptr->m_request >= pool->m_maxRequest)){
                delete ptr;
    }

    // 复用连接，将连接加回连接池
    MutexType::Lock lock(pool->m_mutex);
    pool->m_conns.push_back(ptr);
}



}
}