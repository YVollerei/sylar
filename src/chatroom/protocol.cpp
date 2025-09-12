#include "protocol.h"
#include "json_util.h"


namespace chat{


// 构造函数
ChatMessage::ChatMessage(){}

// 创建一个消息
ChatMessage::ptr ChatMessage::Create(const std::string& v){
    Json::Value json;
    if(!sylar::JsonUtil::FromString(json, v)){
        return nullptr;
    }

    ChatMessage::ptr cm = std::make_shared<ChatMessage>();
    auto names = json.getMemberNames();
    for(auto& i : names){
        cm->m_datas[i] = json[i].asString();
    }
    return cm;
}

// 获取数据
std::string ChatMessage::get(const std::string& name) const{
    auto it = m_datas.find(name);
    return it == m_datas.end() ? "" : it->second;
}

// 设置数据
void ChatMessage::set(const std::string& name, const std::string& val){
    m_datas[name] = val;
}

// 转换为字符串输出
std::string ChatMessage::toString() const{
    Json::Value json;
    for(auto& i : m_datas){
        json[i.first] = i.second;
    }

    return sylar::JsonUtil::ToString(json);
}


}