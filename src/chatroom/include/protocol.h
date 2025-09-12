#pragma once

#include <iostream>
#include <map>
#include <memory>
#include <string>


namespace chat{

class ChatMessage{
public:
    using ptr = std::shared_ptr<ChatMessage>;

    // 构造函数
    ChatMessage();

    // 创建一个消息
    // v: 一个json格式的字符串
    static ChatMessage::ptr Create(const std::string& v);

    // 获取数据
    std::string get(const std::string& name) const;

    // 设置数据
    void set(const std::string& name, const std::string& val);

    // 转换为json格式字符串输出
    std::string toString() const;

private:
    std::map<std::string, std::string> m_datas;
};

}