#include <set>
#include <cstring>
#include "log.h"
#include "config.h"



namespace sylar{


const char* LogLevel::ToString(Level level){
    switch (level){
#define XX(name) case LogLevel::name: return #name;
        XX(DEBUG);
        XX(INFO);
        XX(WARN);
        XX(ERROR);
        XX(FATAL);
#undef XX
        default:
            return "UNKNOW";
    }
}

LogLevel::Level LogLevel::FromString(const std::string& str){
    std::string strlower(str.size(), '\0');
    std::transform(str.begin(), str.end(), strlower.begin(), ::tolower);
#define XX(level, v) if(strlower == #v){ return LogLevel::level; }
    XX(DEBUG, debug);
    XX(INFO, info);
    XX(WARN, warn);
    XX(ERROR, error);
    XX(FATAL, fatal);
#undef XX
    return UNKNOW;
}


LogEvent::LogEvent(std::string loggerName, LogLevel::Level level, const char *file, int32_t line
        , int64_t elapse, uint32_t thread_id, uint64_t fiber_id, time_t time
        , const std::string &thread_name)
    : m_loggerName(loggerName) 
    , m_level(level)
    , m_file(file)
    , m_line(line)
    , m_elapse(elapse)
    , m_threadId(thread_id)
    , m_fiberId(fiber_id)
    , m_time(time)
    , m_threadName(thread_name) {
}


Logger::Logger(const std::string& name): 
    m_name(name), 
    m_level(LogLevel::DEBUG){}

void Logger::log(LogEvent::ptr event){
    // 仅输出大于m_level的日志事件
    if(event->getLevel() >= m_level){
        // 上范围锁
        MutexType::Lock lock(m_mutex);
        // 对所有appender进行log
        if(!m_appenders.empty()){
            for(auto& appender: m_appenders){
                appender->log(event);
            }
        } else if(m_root) {
            // 如果没有配置appender，就使用主日志器m_root的appenders进行log
            for(auto& appender : m_root->m_appenders){
                appender->log(event);
            }
        }
    }
}

// 如果日志事件event的日志级别大于DEBUG，则对其进行log
// void Logger::debug(LogEvent::ptr event){
//     LogLevel::Level tmp = m_level;
//     m_level = LogLevel::DEBUG;
//     log(event);
//     m_level = tmp;
// }

// void Logger::info(LogEvent::ptr event){
//     LogLevel::Level tmp = m_level;
//     m_level = LogLevel::INFO;
//     log(event);
//     m_level = tmp;
// }

// void Logger::warn(LogEvent::ptr event){
//     LogLevel::Level tmp = m_level;
//     m_level = LogLevel::WARN;
//     log(event);
//     m_level = tmp;
// }

// void Logger::error(LogEvent::ptr event){
//     LogLevel::Level tmp = m_level;
//     m_level = LogLevel::ERROR;
//     log(event);
//     m_level = tmp;
// }

// void Logger::fatal(LogEvent::ptr event){
//     LogLevel::Level tmp = m_level;
//     m_level = LogLevel::FATAL;
//     log(event);
//     m_level = tmp;
// }

void Logger::addAppender(LogAppender::ptr appender){
    MutexType::Lock lock(m_mutex);
    m_appenders.push_back(appender);
}

void Logger::delAppender(LogAppender::ptr appender){
    MutexType::Lock lock(m_mutex);
    for(auto it = m_appenders.begin(); it != m_appenders.end(); ++it){
        if(*it == appender){
            m_appenders.erase(it);
            break;
        }
    }
}

void Logger::clearAppenders(){
    MutexType::Lock lock(m_mutex);
    m_appenders.clear();
}

void Logger::setLevel(LogLevel::Level level){
    m_level = level;
}

std::string Logger::toYamlString() const {
    YAML::Node node(YAML::NodeType::Map);
    node["name"] = m_name;
    node["level"] = LogLevel::ToString(m_level);
    // 读取m_appenders，上范围锁
    MutexType::Lock lock(m_mutex);

    for(const auto& a : m_appenders){
        node["appenders"].push_back(YAML::Load(a->toYamlString()));
    }
    std::stringstream ss;
    ss << node;
    return ss.str();
}


void LogAppender::setFormatter(LogFormatter::ptr formatter) {
    // 创建一个MutexType的范围锁
    MutexType::Lock lock(m_mutex);   
    m_formatter = formatter;
}

LogFormatter::ptr LogAppender::getFormatter() const {
    // 创建一个MutexType的范围锁
    MutexType::Lock lock(m_mutex);
    return m_formatter; 
}



StdoutLogAppender::StdoutLogAppender()
    : LogAppender(LogFormatter::ptr(new LogFormatter)){
};

void StdoutLogAppender::log(LogEvent::ptr event){
    if(m_formatter){
        MutexType::Lock lock(m_mutex);
        m_formatter->format(std::cout, event);
    } else {
        MutexType::Lock lock(m_mutex);
        m_defaultFormatter->format(std::cout, event);
    }
}

std::string StdoutLogAppender::toYamlString() const {
    // 上范围锁
    MutexType::Lock lock(m_mutex);

    YAML::Node node(YAML::NodeType::Map);
    node["type"] = "StdoutLogAppender";
    // formatter不为默认值时才输出其pattern
    if(m_formatter){
        node["pattern"] = m_formatter->getPattern();
    }
    std::stringstream ss;
    ss << node;
    return ss.str();
}

FileLogAppender::FileLogAppender(const std::string& filename)
    : LogAppender(LogFormatter::ptr(new LogFormatter))
    , m_filename(filename){
}

void FileLogAppender::log(LogEvent::ptr event){
    // 定时reopen文件，防止因文件被其他线程删除等原因而log失败
    uint64_t now = event->getTime();
    if(now >= (m_lastTime + 3)){
        if(!reopen()){
            std::cerr << "reopen fail, file name=" << m_filename << std::endl;
        }
        m_lastTime = now;
    }
    // 上范围锁
    MutexType::Lock lock(m_mutex);
    // log
    if(m_filestream){
        if(m_formatter){
            m_formatter->format(m_filestream, event);
        } else {
            m_defaultFormatter->format(m_filestream, event);
        }
    }
}

std::string FileLogAppender::toYamlString() const {
    // 上范围锁
    MutexType::Lock lock(m_mutex);

    YAML::Node node(YAML::NodeType::Map);
    node["type"] = "FileLogAppender";
    node["file"] = m_filename;
    // formatter不为默认值时才输出其pattern
    if(m_formatter){
        node["pattern"] = m_formatter->getPattern();
    }
    std::stringstream ss;
    ss << node;
    return ss.str();
}

bool FileLogAppender::reopen(){
    if(m_filestream){
        m_filestream.close();
    }
    m_filestream.open(m_filename, std::ios::app);
    return !!m_filestream;
}


class MessageFormatItem: public LogFormatter::FormatItem{
public:
    MessageFormatItem(const std::string& str = ""){}
    void format(std::ostream& os, LogEvent::ptr event) override {
        os << event->getContent();
    }
};

class LevelFormatItem: public LogFormatter::FormatItem{
public:
    LevelFormatItem(const std::string& str = ""){}
    void format(std::ostream& os, LogEvent::ptr event) override {
        os << LogLevel::ToString(event->getLevel());
    }
};

class LoggerNameFormatItem: public LogFormatter::FormatItem{
public:
    LoggerNameFormatItem(const std::string& str = ""){}
    void format(std::ostream& os, LogEvent::ptr event) override {
        os << event->getLoggerName();
    }
};

class DateTimeFormatItem: public LogFormatter::FormatItem{
public:
    DateTimeFormatItem(const std::string& format = "%Y-%m-%d %H:%M:%S")
    : m_format(format){
        if(m_format.empty()){
            m_format = "%Y-%m-%d %H:%M:%S";
        }
    }

    void format(std::ostream& os, LogEvent::ptr event) override {    
        time_t time = event->getTime();
        struct tm* tm = localtime(&time);
        char buf[64];
        strftime(buf, sizeof(buf), m_format.c_str(), tm);
        os << buf;
    }

private:
    std::string m_format;
};

class ElapseFormatItem: public LogFormatter::FormatItem{
public:
    ElapseFormatItem(const std::string& str = ""){}
    void format(std::ostream& os, LogEvent::ptr event) override {
        os << event->getElapse();
    }
};

class FilenameFormatItem: public LogFormatter::FormatItem{
public:
    FilenameFormatItem(const std::string& str = ""){}
    void format(std::ostream& os, LogEvent::ptr event) override {
        os << event->getFile();
    }
};

class LineFormatItem: public LogFormatter::FormatItem{
public:
    LineFormatItem(const std::string& str = ""){}
    void format(std::ostream& os, LogEvent::ptr event) override {
        os << event->getLine();
    }
};

class ThreadIdFormatItem: public LogFormatter::FormatItem{
public:
    ThreadIdFormatItem(const std::string& str = ""){}
    void format(std::ostream& os, LogEvent::ptr event) override {
        os << event->getThreadId();
    }
};

class FiberIdFormatItem: public LogFormatter::FormatItem{
public:
    FiberIdFormatItem(const std::string& str = ""){}
    void format(std::ostream& os, LogEvent::ptr event) override {
        os << event->getFiberId();
    }
};

class ThreadNameFormatItem: public LogFormatter::FormatItem{
public:
    ThreadNameFormatItem(const std::string& str = ""){}
    void format(std::ostream& os, LogEvent::ptr event) override {
        os << event->getThreadName();
    }
};

class PercentSignFormatItem: public LogFormatter::FormatItem{
public:
    PercentSignFormatItem(const std::string& str = ""){}
    void format(std::ostream& os, LogEvent::ptr event) override {
        os << "%";
    }
};

class TabFormatItem: public LogFormatter::FormatItem{
public:
    TabFormatItem(const std::string& str = ""){}
    void format(std::ostream& os, LogEvent::ptr event) override {
        os << '\t';
    }
};

class NewLineFormatItem: public LogFormatter::FormatItem{
public:
    NewLineFormatItem(const std::string& str = ""){}
    void format(std::ostream& os, LogEvent::ptr event) override {
        os << std::endl;
    }
};

class StringFormatItem: public LogFormatter::FormatItem{
public:
    StringFormatItem(const std::string& str = ""): m_string(str){}
    void format(std::ostream& os, LogEvent::ptr event) override {
        os << m_string;
    }

private:
    std::string m_string;
};


// 初始化LogFormatter，默认pattern为"%d{%Y-%m-%d %H:%M:%S}%T%t%T%N%T%F%T[%p]%T[%c]%T%f:%l%T%m%n" 
LogFormatter::LogFormatter(const std::string& pattern):
    m_pattern(pattern),
    m_error(false){
        init();
    }


std::ostream& LogFormatter::format(std::ostream& os, LogEvent::ptr event){
    for(auto& formatItem : m_items){
        formatItem->format(os, event);
    }
    return os;
}


void LogFormatter::init(){
    // <type, str>
    // type: 为0时表示为普通字符串，为1时表示为需要解析的模板参数
    // str: 存储字符串内容（普通字符串 or 模板参数）
    std::vector<std::pair<int, std::string>> vec;

    // 模板参数中只有%d（日期时间）需要额外存储模板字符串，所以使用一个单独的变量dataFormat来存储
    std::string dateFormat;
    // 存储常规字符串
    std::string normalString;
    // 状态机，true表示正在解析普通字符串，false表示正在解析模板参数或模板字符串
    bool parsing_string = true;

    for(size_t i = 0; i < m_pattern.size(); ++i){
        std::string c = std::string(1, m_pattern[i]);
        if(c == "%"){
            if(parsing_string){
                // 解析常规字符串时碰到%，本段常规字符串的解析完成，状态机变为解析模板字符串模式
                if(!normalString.empty()){
                    vec.push_back(std::make_pair(0, normalString));
                    normalString.clear();
                }
                parsing_string = false;
                continue;
            } else {
                // 解析模板参数时碰到%，说明是转义%
                vec.push_back(std::make_pair(1, c));
                parsing_string = true;                
            }
        } else {
            if(parsing_string){
                // 解析常规字符串时，不断将当前字符加入normalString，直到遇到%
                normalString += c;
                continue;
            } else {
                // 解析模板字符：直接将模板字符加入vec
                vec.push_back(std::make_pair(1, c));   

                // 对日期时间（%d），还需要另外解析dateFormat
                if(c == "d"){
                    ++i;
                    if(m_pattern[i] != '{'){
                        // %d后没有跟 {}，dateFormat为空，解析结果依赖DataFormatItem类的默认实现
                        continue;
                    } else {
                        ++i;
                        // 将 {} 之间的所有字符都加入dateFormat
                        while(i < m_pattern.size() && m_pattern[i] != '}'){
                            dateFormat.push_back(m_pattern[i]);
                            ++i;
                        }
                        // 如果遍历到m_pattern尾部都没有遇到'}'，说明大括号没有闭合，解析错误
                        if(i == m_pattern.size() && m_pattern[i - 1] != '}'){
                            // log中加入错误信息
                            vec.push_back(std::make_pair(0, "<<Pattern Error>>"));
                            dateFormat.clear();
                            m_error = true;
                        }
                    }
                }
                // 模板字符串解析完成，状态机转为默认状态（即解析常规字符串）
                parsing_string = true;
            }
        }
    }
    // 将尾部的常规字符串也加入vec
    if(!normalString.empty()){
        vec.push_back(std::pair(0, normalString));
        normalString.clear();
    }

    // 字符串到具体FormatItem类的映射，相当于一个简易工厂类
    // 利用宏函数初始化map的成员，两个宏参数：
    // str：通过#str将str的内容字符串化，指定std::function需要生成FormatItem的哪个派生类
    // std::function：接收一个字符串，用该字符串初始化指定的派生类
    static std::map<std::string, std::function<FormatItem::ptr(const std::string& str)>> s_format_items = {
#define XX(str, C) {#str, [](const std::string& fmt){ return FormatItem::ptr(new C(fmt)); } }

        XX(m, MessageFormatItem),       // m: 消息
        XX(p, LevelFormatItem),         // p: 日志级别
        XX(c, LoggerNameFormatItem),    // c: 日志器名称
        XX(d, DateTimeFormatItem),      // d: 日期时间
        XX(r, ElapseFormatItem),        // r: 累计毫秒数
        XX(f, FilenameFormatItem),      // f: 文件名
        XX(l, LineFormatItem),          // l: 行号
        XX(t, ThreadIdFormatItem),      // t: 线程号
        XX(F, FiberIdFormatItem),       // F: 协程号
        XX(N, ThreadNameFormatItem),    // N: 线程名称
        XX(%, PercentSignFormatItem),   // %: 百分号
        XX(T, TabFormatItem),           // T: 制表符
        XX(n, NewLineFormatItem),       // n: 换行符

#undef XX
    };

    for(auto& item : vec){
        // 常规字符串
        if(item.first == 0){
            m_items.push_back(FormatItem::ptr(new StringFormatItem(item.second)));
        }
        // 模板参数
        else {
            // 日期时间进行特殊处理，使用dateFormat初始化，其他模板参数使用item.second初始化
            if(item.second == "d"){
                m_items.push_back(FormatItem::ptr(new DateTimeFormatItem(dateFormat)));
            } else {
                auto it = s_format_items.find(item.second);
                if(it != s_format_items.end()){
                    m_items.push_back(FormatItem::ptr(it->second(item.second)));
                } else {
                    // 不合法的模板参数，log记录错误信息
                    m_items.push_back(FormatItem::ptr(new StringFormatItem("<<error_format %" + item.second + ">>")));
                }
            }
        }

        // for debug
        // std::cout << "FormatItem type: " << item.first << ", \tContent: " << item.second << std::endl;
        // if(item.first == 1 && item.second == "d"){
        //     std::cout << "Date Format: " << dateFormat << std::endl;
        // }
    }
    // std::cout << "LogFormatter init complete!" << std::endl;
}


LogEventWrap::LogEventWrap(Logger::ptr logger, LogEvent::ptr event)
    : m_logger(logger)
    , m_event(event){
}

// LogEventWrap析构时对日志事件进行log
LogEventWrap::~LogEventWrap(){
    m_logger->log(m_event);
}

std::stringstream& LogEventWrap::getSS(){
    return m_event->getSS();
}


LogManager::LogManager(){
    m_root.reset(new Logger("root"));
    m_root->addAppender(std::make_shared<StdoutLogAppender>());
    m_loggers[m_root->getName()] = m_root;
    init();
}

Logger::ptr LogManager::getLogger(std::string loggerName){
    // 需要读取m_loggers，上范围锁
    MutexType::Lock lock(m_mutex);

    auto it = m_loggers.find(loggerName);
    // 找到logger就返回该logger
    if(it != m_loggers.end()){
        return it->second;
    }
    // 否则以该名字创建一个logger，其主日志器指向LogManager的主日志器
    Logger::ptr newLogger(std::make_shared<Logger>(loggerName));
    newLogger->m_root = m_root;
    m_loggers[loggerName] = newLogger;
    return newLogger;
}

std::string LogManager::toYamlString() const {
    MutexType::Lock lock(m_mutex);
    YAML::Node node(YAML::NodeType::Map);
    for(const auto& l : m_loggers){
        node["logs"].push_back(YAML::Load(l.second->toYamlString()));
    }
    std::stringstream ss;
    ss << node;
    return ss.str();
}

// ----------------------------------------
// | 与配置系统整合，从配置文件中获取配置信息 |
// ----------------------------------------

// 记录appender信息的结构体
struct LogAppenderDefine{
    int type = 0;   // 1: File, 2: Stdout
    std::string pattern;
    std::string file;

    bool operator==(const LogAppenderDefine& oth) const {
        return type == oth.type
            && pattern == oth.pattern
            && file == oth.file;
    }
};

// 记录Logger相关信息的结构体
struct LoggerDefine{
    std::string name;
    LogLevel::Level level = LogLevel::UNKNOW;
    std::vector<LogAppenderDefine> appenders;

    bool operator==(const LoggerDefine& oth) const {
        return name == oth.name
            && level == oth.level
            && appenders == oth.appenders;
    }

    bool operator!=(const LoggerDefine& oth) const {
        return !(*this == oth);
    }

    bool operator<(const LoggerDefine& oth) const {
        return name < oth.name;
    }
};


// 偏特化Lexical_cast
// Yaml字符串 -> LoggerDefine
template<>
class Lexical_cast<std::string, LoggerDefine>{
public:
    LoggerDefine operator()(const std::string& val){
        YAML::Node node = YAML::Load(val);
        LoggerDefine ld;
        if(!node["name"].IsDefined()){
            std::cerr << "log config error: name is null" << node << std::endl;
            throw std::logic_error("log config name is null");
        }
        // 处理name和level
        ld.name = node["name"].as<std::string>();
        ld.level = LogLevel::FromString(node["level"].IsDefined() ? node["level"].as<std::string>() : "");
        // 处理appenders
        if(node["appenders"].IsDefined()){
            for(auto a : node["appenders"]){
                if(!a["type"].IsDefined()){
                    std::cerr << "log config error: appender type is null" << a << std::endl;
                    continue;
                }
                LogAppenderDefine lad;

                // 不同的appender类型设置不同的type，FileLogAppender还需要获取输出的文件路径
                std::string type = a["type"].as<std::string>();
                if(type == "FileLogAppender"){
                    lad.type = 1;
                    if(!a["file"].IsDefined()){
                        std::cerr << "log config error: FileLogAppender filename is null" << a << std::endl;
                        continue;
                    }
                    lad.file = a["file"].as<std::string>();
                } else if(type == "StdoutLogAppender"){
                    lad.type = 2;
                } else {
                    std::cerr << "log config error: appender type is invalid" << a << std::endl;
                    continue;
                }
                // 以上appender都需要检测是否配置了formatter的pattern
                if(a["pattern"].IsDefined()){
                    lad.pattern = a["pattern"].as<std::string>();
                }
                // 将处理完成的LogAppenderDefine加入appenders中
                ld.appenders.push_back(lad);
            }
        }
        return ld;
    }
};

// LoggerDefine -> Yaml字符串
template<>
class Lexical_cast<LoggerDefine, std::string>{
public:
    std::string operator()(const LoggerDefine& ld){
        YAML::Node node(YAML::NodeType::Map);
        node["name"] = ld.name;
        node["level"] = LogLevel::ToString(ld.level);
        std::stringstream ss_appenders;
        for(const auto& lad : ld.appenders){
            YAML::Node nlad(YAML::NodeType::Map);
            if(lad.type == 1){
                nlad["type"] = "FileLogAppender";
                nlad["file"] = lad.file;
            } else if (lad.type == 2){
                nlad["type"] = "StdoutLogAppender";
            }
            if(!lad.pattern.empty()){
                nlad["pattern"] = lad.pattern;
            }
            node["appenders"].push_back(nlad);
        }
        std::stringstream ss;
        ss << node;
        return ss.str();
    }
};


// 注册 logs 配置项
ConfigVar<std::set<LoggerDefine>>::ptr g_log_config = 
        Config::Lookup("logs", std::set<LoggerDefine>(), "logs config");


// 全局对象在main函数前构造（其构造函数在main函数之前触发）
// 利用这一特性为 g_log_config 配置项添加回调函数
// 回调函数接收LoggerDefine，完成logger的创建 / 修改 / 删除工作
struct LogIniter{
    LogIniter(){
        // SYLAR_LOG_INFO(SYLAR_LOG_ROOT()) << "g_log_config add callback";
        g_log_config->addListener([](const std::set<LoggerDefine>& oldVal,
                                     const std::set<LoggerDefine>& newVal){
            // 监测以下三种情况：新增 / 修改 / 删除
            for(auto& i : newVal){
                auto it = oldVal.find(i);
                Logger::ptr logger;
                if(it == oldVal.end()){
                    // <新增>
                    logger = SYLAR_LOG_NAME(i.name);
                } else {
                    if(i != *it){
                        // <修改>
                        logger = SYLAR_LOG_NAME(i.name);
                    } else {
                        continue;
                    }
                }
                // 根据newVal中的数据成员修改logger配置
                // 设置level
                logger->setLevel(i.level);
                // 设置appenders
                logger->clearAppenders();
                for(auto &a : i.appenders){
                    LogAppender::ptr ap;
                    if(a.type == 1){
                        ap.reset(new FileLogAppender(a.file));
                    } else if(a.type == 2){
                        ap.reset(new StdoutLogAppender());
                    }
                    // pattern非空时设置自定义formatter，否则使用默认formatter
                    if(!a.pattern.empty()){
                        ap->setFormatter(LogFormatter::ptr(new LogFormatter(a.pattern)));
                    }
                    logger->addAppender(ap);
                }
            }

            // <删除>
            for(auto& i : oldVal){
                auto it = newVal.find(i);
                if(it == newVal.end()){
                    // 对配置文件中被删除的logger执行逻辑删除
                    Logger::ptr logger = SYLAR_LOG_NAME(i.name);
                    // 逻辑删除：将Level设置为访问不到的级别，并清空所有appender
                    logger->setLevel(LogLevel::NOTSET);
                    logger->clearAppenders();
                }
            }
        });
    }
};
static LogIniter __log_init;


// 从配置文件中加载日志配置
void LogManager::init(){
    // 需要解决循环依赖问题
    // 需要确保logs配置项初始化，初始化logs配置项需要调用Lookup()，Lookup()中又使用了日志系统，产生循环依赖
    // YAML::Node root = YAML::LoadFile("/home/yu/proj/Sylar/mySylar/bin/conf/log.yml");
    // sylar::Config::LoadFromYaml(root);
    // std::cout << "Log Manager init" << std::endl;
}

}