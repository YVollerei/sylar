# pragma once

#include <iostream>
#include <string>
#include <vector>
#include <list>
#include <map>
#include <functional>
#include <memory>
#include <sstream>
#include <fstream>
#include <cstdint>
#include <cstdarg>
#include <cstdio>
#include "mutex.h"
#include "util.h"
#include "singleton.h"

namespace sylar{

// 日志级别
class LogLevel{
public:
    enum Level{
        UNKNOW = 0,     // 未知级别
        DEBUG = 1,      // DEBUG级别
        INFO = 2,       // INFO级别
        WARN = 3,       // WARN级别
        ERROR = 4,      // ERROR级别
        FATAL = 5,      // FATAL级别
        NOTSET = 100    // NOSET级别，表示不可访问
    };

    static const char* ToString(Level level);

    static Level FromString(const std::string& str);
};


// 日志事件，用于记录日志现场
class LogEvent{
public:
    using ptr = std::shared_ptr<LogEvent>;

    LogEvent(std::string loggerName, LogLevel::Level level, const char *file, int32_t line
        , int64_t elapse, uint32_t thread_id, uint64_t fiber_id, time_t time
        , const std::string &thread_name);

    std::string getFile() const { return m_file; }

    int32_t getLine() const { return m_line; }

    uint32_t getElapse() const { return m_elapse; }

    uint32_t getThreadId() const { return m_threadId; }

    uint32_t getFiberId() const { return m_fiberId; }

    uint64_t getTime() const { return m_time; }

    const std::string& getThreadName() const { return m_threadName; }

    std::string getContent() const { return m_ss.str(); }

    std::stringstream& getSS() { return m_ss; }

    std::string getLoggerName() const { return m_loggerName; }

    LogLevel::Level getLevel() const { return m_level; }

    // 以格式化方式将内容写入m_ss
    template <typename... Args>
    void format(const char* fmt, Args&&... args){
        // 获取格式化字符串的长度
        int len = snprintf(nullptr, 0, fmt, args...);
        if(len >= 0){
            // 调用snprintf，将格式化字符串写入缓冲区
            char* buf = new char[len + 1];
            snprintf(buf, len + 1, fmt, args...);
            m_ss << std::string(buf, len);
            delete[] buf;
        }
    }

private:
    std::string m_loggerName;           // 日志器
    LogLevel::Level m_level;            // 日志级别
    const char* m_file = nullptr;       // 文件名
    int32_t m_line = 0;                 // 行号
    uint32_t m_elapse = 0;              // 程序启动到现在的毫秒数
    uint32_t m_threadId = 0;            // 线程ID
    uint32_t m_fiberId = 0;             // 协程ID
    uint64_t m_time = 0;                // 时间戳
    std::string m_threadName;           // 线程名称
    std::stringstream m_ss;             // 日志内容流
};


// 日志格式器，将日志事件格式化为字符串
class LogFormatter{
public:
    using ptr = std::shared_ptr<LogFormatter>;

    LogFormatter(const std::string& pattern = "%d{%Y-%m-%d %H:%M:%S}%T%t%T%N%T%F%T[%p]%T[%c]%T%f:%l%T%m%n");

    std::ostream& format(std::ostream& os, LogEvent::ptr event);

    bool isError() const { return m_error; }

    std::string getPattern() const { return m_pattern; }

private:
    void init();

public:
    // 抽象基类FormatItem，用于格式化某一项日志内容
    class FormatItem{
    public:
        using ptr = std::shared_ptr<FormatItem>;

        virtual ~FormatItem(){};

        virtual void format(std::ostream& os, LogEvent::ptr event) = 0;
    };

private:
    std::string m_pattern;
    std::vector<FormatItem::ptr> m_items;
    bool m_error;
};


// 日志输出地
class LogAppender{
public:
    using ptr = std::shared_ptr<LogAppender>;
    using MutexType = SpinLock;

    LogAppender(LogFormatter::ptr defaultFormatter)
        : m_defaultFormatter(defaultFormatter){};

    virtual ~LogAppender(){};

    virtual void log(LogEvent::ptr event) = 0;

    void setFormatter(LogFormatter::ptr formatter);

    LogFormatter::ptr getFormatter() const ;

    virtual std::string toYamlString() const = 0;

protected:
    // Logger在调用Appender之前已经判断了日志级别，这里不需要再重复判断level
    // LogLevel::Level m_level;
    LogFormatter::ptr m_formatter;          // 自定义formatter
    LogFormatter::ptr m_defaultFormatter;   // 默认formatter
    mutable MutexType m_mutex;
};

// 输出到控制台的Appender
class StdoutLogAppender: public LogAppender{
public:
    StdoutLogAppender();

    using ptr = std::shared_ptr<StdoutLogAppender>;

    void log(LogEvent::ptr event) override;

    std::string toYamlString() const override;
};


// 输出到文件的Appender
class FileLogAppender: public LogAppender{
public:
    using ptr = std::shared_ptr<FileLogAppender>;

    FileLogAppender(const std::string& filename);

    void log(LogEvent::ptr event) override;

    std::string toYamlString() const override;

private:
    // 重新打开文件（如果文件是打开状态，则先关闭它再打开）
    // 打开成功返回true，否则返回false
    bool reopen();

private:
    std::string m_filename;         // 输出目的地的文件名
    std::ofstream m_filestream;     // 输出目的地的文件流
    uint64_t m_lastTime;            // 上次打开时间
};


class LogManager;

// 日志器
class Logger{
public:
    friend LogManager;

    using ptr = std::shared_ptr<Logger>;
    using MutexType = SpinLock;

    Logger(const std::string& name = "root");

    void log(LogEvent::ptr event);

    // 以下成员函数实现的不是很好（多线程隐患），用处也不大，先删去
    // void debug(LogEvent::ptr event);    // 输出debug级别的日志
    // void info(LogEvent::ptr event);     // 输出info级别的日志
    // void warn(LogEvent::ptr event);     // 输出warn级别的日志
    // void error(LogEvent::ptr event);    // 输出error级别的日志
    // void fatal(LogEvent::ptr event);    // 输出fatal级别的日志

    void addAppender(LogAppender::ptr appender);
    void delAppender(LogAppender::ptr appender);
    void clearAppenders();

    LogLevel::Level getLevel() const { return m_level; };
    void setLevel(LogLevel::Level level);

    std::string getName() const { return m_name; }

    std::string toYamlString() const;

private:
    // 日志器的名称
    std::string m_name;
    // 日志级别，只有高于该级别的日志事件才会被输出
    LogLevel::Level m_level;
    // 日志输出地的集合
    std::list<LogAppender::ptr> m_appenders;
    // 主日志器，当logger没有定义appender时，其行为与该主日志器一致
    Logger::ptr m_root;
    // 锁
    mutable MutexType m_mutex;
};


// RAII类，LogEventWarp封装Logger和LogEvent，在LogEventWarp析构时调用Logger的log方法提交日志事件
class LogEventWrap{
public:
    LogEventWrap(Logger::ptr logger, LogEvent::ptr event);

    ~LogEventWrap();

    LogEvent::ptr getEvent() const { return m_event; }

    std::stringstream& getSS();

private:
    Logger::ptr m_logger;
    LogEvent::ptr m_event;
};


// Logger的管理器，管理主日志器以及所有Logger
// LogManager是创建Logger的唯一方式
class LogManager{
public:
    friend Singleton<LogManager>;

    using MutexType = SpinLock;

    Logger::ptr getLogger(std::string loggerName);

    // init实现从配置文件中加载日志配置
    void init();

    Logger::ptr getRoot() const { return m_root; }

    std::string toYamlString() const;

private:
    // 单例模式，私有的构造函数
    LogManager();

private:
    // 主日志器
    Logger::ptr m_root;
    // 管理包括m_root在内所有日志器的容器
    std::map<std::string, Logger::ptr> m_loggers;
    // Mutex
    mutable MutexType m_mutex;
};

// 使用单例模式管理LogManager
using LoggerMgr = Singleton<LogManager>;

}

// 使用流式方式将日志级别level的日志写入logger
// 这里宏函数替换的是代码段，所以不能使用inline替代宏函数
#define SYLAR_LOG_LEVEL(logger, level) \
    if(logger->getLevel() <= level) \
        sylar::LogEventWrap(logger, std::make_shared<sylar::LogEvent>(logger->getName(), level, __FILE__, __LINE__\
                            , 0, sylar::GetThreadId(), sylar::GetFiberId(), time(0), sylar::GetThreadName())).getSS()

#define SYLAR_LOG_DEBUG(logger) SYLAR_LOG_LEVEL(logger, sylar::LogLevel::DEBUG)

#define SYLAR_LOG_INFO(logger) SYLAR_LOG_LEVEL(logger, sylar::LogLevel::INFO)

#define SYLAR_LOG_WARN(logger) SYLAR_LOG_LEVEL(logger, sylar::LogLevel::WARN)

#define SYLAR_LOG_ERROR(logger) SYLAR_LOG_LEVEL(logger, sylar::LogLevel::ERROR)

#define SYLAR_LOG_FATAL(logger) SYLAR_LOG_LEVEL(logger, sylar::LogLevel::FATAL)


// 使用格式化方式将日志级别level的日志写入logger
// 使用可变参数模板+inline替代宏函数
template<typename... Arg>
inline void SYLAR_LOG_FMT_LEVEL(sylar::Logger::ptr logger, sylar::LogLevel::Level level, const char* fmt, Arg&&... args){
    if(logger->getLevel() <= level){
        sylar::LogEventWrap(logger, std::make_shared<sylar::LogEvent>(logger->getName(), level, __FILE__, __LINE__
                            , 0, sylar::GetThreadId(), 42, time(0), "Thread")).getEvent()->format(fmt, args...);
    }
}

template<typename... Arg>
inline void SYLAR_LOG_FMT_DEBUG(sylar::Logger::ptr logger, const char* fmt, Arg&&... args){
    SYLAR_LOG_FMT_LEVEL(logger, sylar::LogLevel::DEBUG, fmt, args...);
}

template<typename... Arg>
inline void SYLAR_LOG_FMT_INFO(sylar::Logger::ptr logger, const char* fmt, Arg&&... args){
    SYLAR_LOG_FMT_LEVEL(logger, sylar::LogLevel::INFO, fmt, args...);
}

template<typename... Arg>
inline void SYLAR_LOG_FMT_WARN(sylar::Logger::ptr logger, const char* fmt, Arg&&... args){
    SYLAR_LOG_FMT_LEVEL(logger, sylar::LogLevel::WARN, fmt, args...);
}

template<typename... Arg>
inline void SYLAR_LOG_FMT_ERROR(sylar::Logger::ptr logger, const char* fmt, Arg&&... args){
    SYLAR_LOG_FMT_LEVEL(logger, sylar::LogLevel::ERROR, fmt, args...);
}

template<typename... Arg>
inline void SYLAR_LOG_FMT_FATAL(sylar::Logger::ptr logger, const char* fmt, Arg&&... args){
    SYLAR_LOG_FMT_LEVEL(logger, sylar::LogLevel::FATAL, fmt, args...);
}


// 获取LogManager中的主日志器（root）
#define SYLAR_LOG_ROOT() sylar::LoggerMgr::GetInstance()->getRoot()
// 根据名字获取logger
#define SYLAR_LOG_NAME(name) sylar::LoggerMgr::GetInstance()->getLogger(name)