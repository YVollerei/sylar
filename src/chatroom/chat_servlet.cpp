#include "chat_servlet.h"
#include "protocol.h"
#include "log.h"
#include "mutex.h"
#include "util.h"
#include "llm.h"
#include <map>
#include <nlohmann/json.hpp>
#include <thread>

static sylar::Logger::ptr g_logger = SYLAR_LOG_ROOT();

namespace chat{

// <id, session>
std::map<std::string, sylar::http::WSSession::ptr> m_sessions{};
sylar::RWMutex m_mutex;

bool session_exist(const std::string& id){
    sylar::RWMutex::ReadLock lock(m_mutex);
    auto it = m_sessions.find(id);
    return it != m_sessions.end();
}

void session_add(const std::string& id, sylar::http::WSSession::ptr session){
    sylar::RWMutex::WriteLock lock(m_mutex);
    m_sessions[id] = session;
}

void session_del(const std::string& id){
    sylar::RWMutex::WriteLock lock(m_mutex);
    m_sessions.erase(id);
}

// 通知其他session（可以设置不通知自己）
void session_notify(ChatMessage::ptr msg, sylar::http::WSSession::ptr session = nullptr){
    sylar::RWMutex::ReadLock lock(m_mutex);
    // 复制一份session，减少锁的持有时间
    auto sessions = m_sessions;
    lock.unlock();

    for(auto i : sessions){
        if(i.second == session){
            // 可以跳过指定session（比如不通知自己）
            continue;
        }
        // 将消息通知给所有session
        i.second->sendMessage(msg->toString());
    }
}


ChatWSServlet::ChatWSServlet() 
    : sylar::http::WSServlet("ChatWSServlet") {
}

int32_t ChatWSServlet::onConnect(sylar::http::HttpRequest::ptr header,
                                 sylar::http::WSSession::ptr session){
    SYLAR_LOG_INFO(g_logger) << "WebSocket connection established, session=" << session;
    return 0;
}

int32_t ChatWSServlet::onClose(sylar::http::HttpRequest::ptr header,
                               sylar::http::WSSession::ptr session){
    std::string id = header->getHeader("$id");
    SYLAR_LOG_INFO(g_logger) << "WebSocket connection closed, id=" << id << ", session=" << session;

    if(!id.empty()){
        // 从记录中移除id对应的session
        session_del(id);

        // 退出登录需要通知其他人
        ChatMessage::ptr ntf = std::make_shared<ChatMessage>();
        ntf->set("type", "user_leave");
        ntf->set("name", id);
        ntf->set("time", sylar::GetCurrentTimeString());
        session_notify(ntf);
    }
    return 0;
}

int32_t ChatWSServlet::handle(sylar::http::HttpRequest::ptr header,
                              sylar::http::WSFrameMessage::ptr msg_raw,
                              sylar::http::WSSession::ptr session){
    
    SYLAR_LOG_INFO(g_logger) << "WebSocket message received, session=" << session << ", opCode=" << msg_raw->getOpcode() 
                             << ", data=" << msg_raw->getData();

    auto msg = ChatMessage::Create(msg_raw->getData());
    std::string id = header->getHeader("$id");

    if(!msg){
        // 消息内容为空
        if(!id.empty()){
            // 如果之前id记录过，则删除
            sylar::RWMutex::WriteLock lock(m_mutex);
            m_sessions.erase(id);
        }
        return -1;
    }

    ChatMessage::ptr rsp = std::make_shared<ChatMessage>();
    std::string type = msg->get("type");
    if(type == "login_request"){
        // 处理登录协议
        rsp->set("type", "login_response");
        std::string name = msg->get("name");
        if(name.empty()){
            // 登录名为空
            rsp->set("result", "400");
            rsp->set("msg", "name is null");
            return session->sendMessage(rsp->toString());
        }
        if(!id.empty()){
            // 这个用于登录的name之前已经登录过了
            SYLAR_LOG_ERROR(g_logger) << "logined";
            rsp->set("result", "401");
            rsp->set("msg", "logined");
            return session->sendMessage(rsp->toString());           
        }
        if(session_exist(id)){
            SYLAR_LOG_ERROR(g_logger) << "name existed";
            rsp->set("result", "402");
            rsp->set("msg", "name existed");
            return session->sendMessage(rsp->toString());
        }

        // 登录成功
        header->setHeader("$id", name);
        session_add(name, session);
        rsp->set("result", "200");
        rsp->set("msg", "ok");

        // 登录成功需要通知其他人
        ChatMessage::ptr ntf = std::make_shared<ChatMessage>();
        ntf->set("type", "user_enter");
        ntf->set("name", name);
        ntf->set("time", sylar::GetCurrentTimeString());
        session_notify(ntf, session);

        SYLAR_LOG_INFO(g_logger) << "handle send message: " << rsp->toString();
        session->sendMessage(rsp->toString());
    } else if(type == "send_request"){
        // 处理消息发送协议
        rsp->set("type", "send_response");
        std::string msgBody = msg->get("msg");
        if(msgBody.empty()){
            // 消息内容为空
            rsp->set("result", "500");
            rsp->set("msg", "msg is null");
            return session->sendMessage(rsp->toString());
        }
        if(id.empty()){
            // 不能没有登录就发消息
            rsp->set("result", "501");
            rsp->set("msg", "not login");
            return session->sendMessage(rsp->toString()); 
        }

        rsp->set("result", "200");
        rsp->set("msg", "ok");

        // 发送成功也需要通知其他人
        ChatMessage::ptr ntf = std::make_shared<ChatMessage>();
        ntf->set("type", "message");
        ntf->set("name", id);
        ntf->set("time", sylar::GetCurrentTimeString());
        ntf->set("msg", msgBody);
        session_notify(ntf);
        
        SYLAR_LOG_INFO(g_logger) << "handle send message: " << rsp->toString();
        session->sendMessage(rsp->toString());

        // 检查是否向deepseek请求（以@deepseek开头）
        if (msgBody.find("@deepseek") == 0 || msgBody.find("@DeepSeek") == 0) {
            // 提取问题内容
            std::string question = msgBody.substr(9);   // 去掉"@deepseek"前缀

            if(!question.empty()){
                // 先给客户端一个响应
                ChatMessage::ptr ntf = std::make_shared<ChatMessage>();
                ntf->set("type", "message");
                ntf->set("name", "DeepSeek");
                ntf->set("time", sylar::GetCurrentTimeString());
                ntf->set("msg", "正在请求DeepSeek……");
                
                // 广播消息
                session_notify(ntf);                

                // 异步处理DeepSeek请求，避免阻塞当前线程
                std::thread([this, question]() {
                    // 调用DeepSeek API
                    chat::DeepSeekRequest deepseek;
                    std::string deepseekResponse = deepseek.callAPI(question);
                    
                    // 构造广播消息
                    ChatMessage::ptr ntf = std::make_shared<ChatMessage>();
                    ntf->set("type", "message");
                    ntf->set("name", "DeepSeek");
                    ntf->set("time", sylar::GetCurrentTimeString());
                    ntf->set("msg", deepseekResponse);
                    
                    // 广播消息
                    session_notify(ntf);
                }).detach();                
            }
        }
    }

    return 0;
}

}