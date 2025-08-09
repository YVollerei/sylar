#pragma once

#include <memory>
#include <string>
#include "address.h"



namespace sylar{

/*
     foo://user@sylar.com:8042/over/there?name=ferret#nose
       \_/   \______________/\_________/ \_________/ \__/
        |           |            |            |        |
     scheme     authority       path        query   fragment
*/

class Uri{
public:
    using ptr = std::shared_ptr<Uri>;

    // 创建Uri对象，解析成功时返回Uri对象，解析失败返回nullptr
    static Uri::ptr Create(const std::string& uristr);

    // 构造函数
    Uri();

    // 返回数据成员
    const std::string& getScheme() const { return m_scheme; }
    const std::string& getUserinfo() const { return m_userinfo; }
    const std::string& getHost() const { return m_host; }
    const std::string& getPath() const;
    const std::string& getQuery() const { return m_query; }
    const std::string& getFragment() const { return m_fragment; }
    int32_t getPort() const;

    // 设置数据成员
    void setScheme(const std::string& v) { m_scheme = v; }
    void setUserinfo(const std::string& v) { m_userinfo = v; }
    void setHost(const std::string& v) { m_host = v; }
    void setPath(const std::string& v) { m_path = v; }
    void setQuery(const std::string& v) { m_query = v; }
    void setFragment(const std::string& v) { m_fragment = v; }
    void setPort(int32_t v) { m_port = v; }

    // 序列化输出到流
    std::ostream& dump(std::ostream& os) const;

    // 转为字符串
    std::string toString() const;

    // 从Uri类获取Address对象
    Address::ptr createAddress() const;

private:
    // 是否是默认端口
    bool isDefaultPort() const;

private:
    // scheme
    std::string m_scheme;
    // 用户信息
    std::string m_userinfo;
    // host
    std::string m_host;
    // 路径
    std::string m_path;
    // 查询参数
    std::string m_query;
    // fragment
    std::string m_fragment;
    // 端口号
    int32_t m_port;

};


}