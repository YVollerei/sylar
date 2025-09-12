# LLM配置说明

## 配置文件

LLM相关的配置存储在 `llm.yml` 文件中：

```yaml
llm:
    deepseek:
        api_url: "https://api.deepseek.com/chat/completions"
        api_key: "your_deepseek_api_key_here"
```

## 配置说明

- `api_url`: DeepSeek API的请求地址
- `api_key`: 你的DeepSeek API密钥

## 使用方法

1. 将你的DeepSeek API密钥填入 `api_key` 字段
2. 如果需要使用其他API地址，可以修改 `api_url` 字段
3. 重启程序，配置会自动加载

## 在聊天室中使用

在聊天室中发送以 `@deepseek` 开头的消息即可调用AI功能，例如：
- `@deepseek 你好，请介绍一下自己`
- `@deepseek 请帮我写一个Hello World程序`

AI的回复会以"DeepSeek"的名义发送到聊天室中。
