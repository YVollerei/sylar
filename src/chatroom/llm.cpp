#include "llm.h"
#include <nlohmann/json.hpp>
#include <cpr/cpr.h>

using json = nlohmann::json;

namespace chat{

static sylar::Logger::ptr g_logger = SYLAR_LOG_NAME("llm");

// 定义配置变量
sylar::ConfigVar<std::string>::ptr DeepSeekRequest::s_deepseek_api_url = 
    sylar::Config::Lookup<std::string>("llm.deepseek.api_url", "https://api.deepseek.com/chat/completions", "DeepSeek API URL");

sylar::ConfigVar<std::string>::ptr DeepSeekRequest::s_deepseek_api_key = 
    sylar::Config::Lookup<std::string>("llm.deepseek.api_key", "", "DeepSeek API Key");

DeepSeekRequest::DeepSeekRequest() {
    API_URL = s_deepseek_api_url->getValue();
    API_KEY = s_deepseek_api_key->getValue();
}

std::string DeepSeekRequest::callAPI(const std::string& question) {
    try {
        // 构造请求体
        json payload = {
            {"model", "deepseek-chat"},
            {"messages", {
                {{"role", "user"}, {"content", question}}
            }},
            {"temperature", 0.7},
            {"max_tokens", 2000}
        };
        
        // 发送请求
        cpr::Response r = cpr::Post(
            cpr::Url{API_URL},
            cpr::Header{
                {"Authorization", "Bearer " + API_KEY},
                {"Content-Type", "application/json"}
            },
            cpr::Body{payload.dump()}
        );
        
        // 检查响应状态
        if (r.status_code != 200) {
            SYLAR_LOG_ERROR(g_logger) << "DeepSeek API error: " << r.status_code << " - " << r.text;
            return "DeepSeek服务暂时不可用，请稍后再试。";
        }
        
        // 解析响应
        json response = json::parse(r.text);
        if (response.contains("choices") && !response["choices"].empty()) {
            return response["choices"][0]["message"]["content"].get<std::string>();
        } else {
            return "抱歉，我暂时无法回答这个问题。";
        }
    } catch (const std::exception& e) {
        SYLAR_LOG_ERROR(g_logger) << "DeepSeek API exception: " << e.what();
        return "DeepSeek服务调用失败。";
    }
}


}