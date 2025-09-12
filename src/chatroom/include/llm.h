#pragma once
#include "config.h"
#include "log.h"

namespace chat{


class LLMRequest{
public:
    LLMRequest(){}

    virtual std::string callAPI(const std::string& question) = 0;

protected:
    std::string API_URL;
    std::string API_KEY;
};


class DeepSeekRequest: public LLMRequest{
public:
    DeepSeekRequest();
    virtual std::string callAPI(const std::string& question);
    
    // 配置变量
    static sylar::ConfigVar<std::string>::ptr s_deepseek_api_url;
    static sylar::ConfigVar<std::string>::ptr s_deepseek_api_key;
};


}