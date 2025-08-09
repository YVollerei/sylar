#pragma once

#include <memory>
#include <string>
#include <sstream>
#include <map>
#include <vector>
#include <list>
#include <set>
#include <map>
#include <unordered_set>
#include <unordered_map>
#include <functional>
#include <boost/lexical_cast.hpp>
#include <yaml-cpp/yaml.h>
#include "log.h"
#include "mutex.h"


namespace sylar{


// F：转换源类型；T：转换目标类型
// 泛化的版本，可直接用作简单类型的转换，或被其他特化版本递归调用
template<typename F, typename T>
class Lexical_cast{
public:
    T operator()(const F& val){
        return boost::lexical_cast<T>(val);
    }
};


// vector -> Yaml格式字符串
template<typename T>
class Lexical_cast<std::vector<T>, std::string>{
public:
    std::string operator()(const std::vector<T> vec){
        YAML::Node node(YAML::NodeType::Sequence);
        for(auto& i : vec){
            // 递归地将vec的元素转换为Yaml字符串格式
            node.push_back(YAML::Load(Lexical_cast<T, std::string>()(i)));
        }
        // 使用stringstream来接收Yaml格式字符串
        std::stringstream ss;
        ss << node;
        return ss.str();
    }
};

// Yaml格式字符串 -> vector
template<typename T>
class Lexical_cast<std::string, std::vector<T>>{
public:
    std::vector<T> operator()(const std::string str){
        // 使用YAML::Load解析Yaml格式字符串
        YAML::Node nodes = YAML::Load(str);
        std::vector<T> vec;
        std::stringstream ss;
        for(const auto& node : nodes){
            // 使用使用stringstream来接收Yaml格式字符串
            ss.str("");
            ss << node;
            // 递归地将Yaml格式字符串转换为vec的元素
            vec.push_back(Lexical_cast<std::string, T>()(ss.str()));
        }
        return vec;
    }
};

// list、set、unordered_set：实现类似vector，NodeType都为Sequence
// map、unordered_map：NodeType为Map，只支持了key为std::string

// list
// list -> Yaml格式字符串
template<typename T>
class Lexical_cast<std::list<T>, std::string>{
public:
    std::string operator()(const std::list<T> lst){
        YAML::Node node(YAML::NodeType::Sequence);
        for(auto& i : lst){
            node.push_back(YAML::Load(Lexical_cast<T, std::string>()(i)));
        }
        std::stringstream ss;
        ss << node;
        return ss.str();
    }
};

// Yaml格式字符串 -> list
template<typename T>
class Lexical_cast<std::string, std::list<T>>{
public:
    std::list<T> operator()(const std::string str){
        YAML::Node nodes = YAML::Load(str);
        std::list<T> lst;
        std::stringstream ss;
        for(const auto& node : nodes){
            ss.str("");
            ss << node;
            lst.push_back(Lexical_cast<std::string, T>()(ss.str()));
        }
        return lst;
    }
};

// set
// set -> Yaml格式字符串
template<typename T>
class Lexical_cast<std::set<T>, std::string>{
public:
    std::string operator()(const std::set<T> st){
        YAML::Node node(YAML::NodeType::Sequence);
        for(auto& i : st){
            node.push_back(YAML::Load(Lexical_cast<T, std::string>()(i)));
        }
        std::stringstream ss;
        ss << node;
        return ss.str();
    }
};

// Yaml格式字符串 -> set
template<typename T>
class Lexical_cast<std::string, std::set<T>>{
public:
    std::set<T> operator()(const std::string str){
        YAML::Node nodes = YAML::Load(str);
        std::set<T> st;
        std::stringstream ss;
        for(const auto& node : nodes){
            ss.str("");
            ss << node;
            st.insert(Lexical_cast<std::string, T>()(ss.str()));
        }
        return st;
    }
};

// unordered_set
// unordered_set -> Yaml格式字符串
template<typename T>
class Lexical_cast<std::unordered_set<T>, std::string>{
public:
    std::string operator()(const std::unordered_set<T> ust){
        YAML::Node node(YAML::NodeType::Sequence);
        for(auto& i : ust){
            node.push_back(YAML::Load(Lexical_cast<T, std::string>()(i)));
        }
        std::stringstream ss;
        ss << node;
        return ss.str();
    }
};

// Yaml格式字符串 -> unordered_set
template<typename T>
class Lexical_cast<std::string, std::unordered_set<T>>{
public:
    std::unordered_set<T> operator()(const std::string str){
        YAML::Node nodes = YAML::Load(str);
        std::unordered_set<T> ust;
        std::stringstream ss;
        for(const auto& node : nodes){
            ss.str("");
            ss << node;
            ust.insert(Lexical_cast<std::string, T>()(ss.str()));
        }
        return ust;
    }
};

// map，只支持key类型为std::string
// map -> Yaml格式字符串
template<typename T>
class Lexical_cast<std::map<std::string, T>, std::string>{
public:
    std::string operator()(const std::map<std::string, T> mp){
        YAML::Node node(YAML::NodeType::Map);
        for(auto& i : mp){
            node[i.first] = YAML::Load(Lexical_cast<T, std::string>()(i.second));
        }
        std::stringstream ss;
        ss << node;
        return ss.str();
    }
};

// Yaml格式字符串 -> map
template<typename T>
class Lexical_cast<std::string, std::map<std::string, T>>{
public:
    std::map<std::string, T> operator()(const std::string str){
        YAML::Node nodes = YAML::Load(str);
        std::map<std::string, T> mp;
        std::stringstream ss;
        for(const auto& node : nodes){
            ss.str("");
            ss << node.second;
            mp.insert(std::make_pair(node.first.Scalar(),
                                     Lexical_cast<std::string, T>()(ss.str())));
        }
        return mp;
    }
};

// unordered_map，只支持key类型为std::string
// unordered_map -> Yaml格式字符串
template<typename T>
class Lexical_cast<std::unordered_map<std::string, T>, std::string>{
public:
    std::string operator()(const std::unordered_map<std::string, T> mp){
        YAML::Node node(YAML::NodeType::Map);
        for(auto& i : mp){
            node[i.first] = YAML::Load(Lexical_cast<T, std::string>()(i.second));
        }
        std::stringstream ss;
        ss << node;
        return ss.str();
    }
};

// Yaml格式字符串 -> unordered_map
template<typename T>
class Lexical_cast<std::string, std::unordered_map<std::string, T>>{
public:
    std::unordered_map<std::string, T> operator()(const std::string str){
        YAML::Node nodes = YAML::Load(str);
        std::unordered_map<std::string, T> ump;
        std::stringstream ss;
        for(const auto& node : nodes){
            ss.str("");
            ss << node.second;
            ump.insert(std::make_pair(node.first.Scalar(),
                                     Lexical_cast<std::string, T>()(ss.str())));
        }
        return ump;
    }
};


class ConfigVarBase{
public:
    using ptr = std::shared_ptr<ConfigVarBase>;

    ConfigVarBase(const std::string& name, const std::string& description = "")
        :m_name(name)
        ,m_description(description){
    }

    virtual ~ConfigVarBase(){}

    std::string getName() const { return m_name; }

    std::string getDescription() const { return m_description; }

    virtual std::string getTypename() const = 0;

    // 将配置参数的值转换为字符串
    virtual std::string toString() = 0;

    // 从字符串中获取配置参数初始值
    virtual bool fromString(const std::string& val) = 0;

private:
    // 配置参数的名称
    std::string m_name;
    // 配置参数的描述
    std::string m_description;
};


// FromStr和ToStr：两个仿函数，用于将字符串转换为数值类型 / 将数值转换为字符串
// FromStr: T operator(const std::string&)
// ToStr: std::string operator(const T&)
template<typename T, typename FromStr = Lexical_cast<std::string, T>
                   , typename ToStr = Lexical_cast<T, std::string>>
class ConfigVar: public ConfigVarBase{
public:
    using ptr = std::shared_ptr<ConfigVar>;
    using on_change_cb = std::function<void(const T& oldVal, const T& newVal)>;
    using RWMutexType = RWMutex;

    ConfigVar(const std::string& name
            , const T& val
            , const std::string& description = "")
        : ConfigVarBase(name, description)
        , m_val(val){
    }

    // 调用ToStr()将配置值转换为Yaml字符串返回
    std::string toString() override {
        try{
            RWMutexType::ReadLock lock(m_mutex);
            // return boost::lexical_cast<std::string>(m_val);
            return ToStr()(m_val);
        } catch(std::exception& e) {
            SYLAR_LOG_ERROR(SYLAR_LOG_ROOT()) << "ConfigVar::toString exception: "
                << e.what() << " convert: " << typeid(m_val).name() << " to string";
        }
        return "";
    }

    // 调用FromStr()将Yaml字符串解析为配置值
    bool fromString(const std::string& val) override {
        try{
            // setValue 中进行了加锁操作，这里不需要额外加锁
            // m_val = boost::lexical_cast<T>(val);
            setValue(FromStr()(val));
            return true;
        } catch(std::exception& e) {
            SYLAR_LOG_ERROR(SYLAR_LOG_ROOT()) << "ConfiVar::fromString exception: "
                << e.what() << " convert string to " << typeid(m_val).name(); 
        }
        return false;
    }

    // 获取配置项的值
    const T getValue() const {
        RWMutexType::ReadLock lock(m_mutex);
        return m_val;
    }
    // 设置配置项的值
    void setValue(const T& val){
        // 先读后写
        {
            // 使用{}来控制RAII类的作用范围
            RWMutexType::ReadLock lock(m_mutex);
            if(val == m_val){
                return;
            }
            // 如果配置项的值发生了变化，通知所有回调函数
            for(auto cb : m_cbs){
                cb.second(m_val, val);
            }
        }
        RWMutexType::WriteLock lock(m_mutex);
        m_val = val;
    }

    std::string getTypename() const override { return typeid(T).name(); }

    // 添加回调函数，返回该回调函数的唯一id
    uint64_t addListener(on_change_cb cb){
        // 自动创建回调函数对应的key
        static uint64_t s_cbfun_id = 0;

        RWMutexType::WriteLock lock(m_mutex);
        ++s_cbfun_id;
        m_cbs[s_cbfun_id] = cb;
        return s_cbfun_id;
    };

    void delListener(uint64_t key){
        RWMutexType::WriteLock lock(m_mutex);
        m_cbs.erase(key);
    };

    on_change_cb getListener(uint64_t key){
        RWMutexType::ReadLock lock(m_mutex);
        auto it = m_cbs.find(key);
        return it == m_cbs.end() ? nullptr : it->second;
    };

    void clearListener(){
        RWMutexType::WriteLock lock(m_mutex);
        m_cbs.clear();
    };


private:
    // 配置项的值
    T m_val;
    // 管理回调函数的map
    std::map<uint64_t, on_change_cb> m_cbs;
    // 读写锁
    mutable RWMutexType m_mutex;
};


// ConfigVar的管理器，一个类单例类
class Config{
public:
    using ConfigVarMap = std::unordered_map<std::string, ConfigVarBase::ptr>;
    using RWMutexType = RWMutex;

    // 根据name在容器中查找配置项
    template<typename T>
    static typename ConfigVar<T>::ptr Lookup(const std::string& name){
        // 这个Lookup版本只进行读操作，所以上读锁
        RWMutexType::ReadLock lock(GetMutex());

        auto it = GetDatas().find(name);
        if(it != GetDatas().end()){
            // dynamic_pointer_cast可以理解为作用于shared_ptr上的dynamic_cast
            return std::dynamic_pointer_cast<ConfigVar<T>>(it->second);
        }
        return nullptr;
    }    
    
    // 在容器中查找配置项，如果找不到就尝试新增配置项
    template<typename T>
    static typename ConfigVar<T>::ptr Lookup(const std::string& name, 
            const T& default_value, const std::string& description = ""){
        auto& mp = GetDatas();
        // 先上一个读锁，进行查询操作
        {
            RWMutexType::ReadLock lock(GetMutex());
            auto it = mp.find(name);
            if(it != GetDatas().end()){
                return Config::pointer_cast<T>(name, it->second);
            }
        }

        // 检查name中是否所有字符都合法
        if(name.find_first_not_of("1234567890._abcdefghijklmnopqrstuvwxyz")
            != std::string::npos){
            // name中存在非法字符，写入错误log并抛出invalid_argument异常
            SYLAR_LOG_ERROR(SYLAR_LOG_ROOT()) << "Lookup name invalid: " << name;
            throw std::invalid_argument(name);
        }

        // 如果查询失败，就尝试在容器中新增一个配置参数项
        // 上写锁，进行插入操作
        RWMutexType::WriteLock lock(GetMutex());
        // 再次检查 name 是否存在，避免多线程重复插入的问题
        auto it = mp.find(name);
        if(it != mp.end()){
            return Config::pointer_cast<T>(name, it->second);
        }
        typename ConfigVar<T>::ptr newConfigVar = std::make_shared<ConfigVar<T>>(name, default_value, description);
        mp[name] = newConfigVar;
        // SYLAR_LOG_DEBUG(SYLAR_LOG_ROOT()) << "Add config name: " << name << ", type: "<< typeid(T).name();
        // SYLAR_LOG_DEBUG(SYLAR_LOG_ROOT()) << " -Add config: " << name;
        return newConfigVar;
    }

    // 查找name，并返回其父类指针（利用多态性）
    static ConfigVarBase::ptr LookupBase(const std::string& name);

    // 从Yaml中加载配置
    static void LoadFromYaml(const YAML::Node& root);

    // Visit接收一个回调函数cb，对Config管理的所有配置项应用该回调函数
    static void Visit(std::function<void(ConfigVarBase::ptr)> cb);

private:
    // 封装 dynamic_pointer_cast 和类型检查逻辑操作
    template<typename T>
    static typename ConfigVar<T>::ptr pointer_cast(const std::string& name, ConfigVarBase::ptr val){
        typename ConfigVar<T>::ptr tmp = std::dynamic_pointer_cast<ConfigVar<T>>(val);;
        if(tmp){
            SYLAR_LOG_INFO(SYLAR_LOG_ROOT()) << "Lookup name=" << name << "exists.";
            return tmp;
        } else {
            SYLAR_LOG_ERROR(SYLAR_LOG_ROOT()) << "Lookup name=" << name << ", but type not <"
                << typeid(T).name() << ">, real type=<" << val->getTypename() << ">";
        }
        return nullptr;
    }

    // 使用静态成员函数获取数据，避免静态变量的初始化顺序问题（见Effective C++条款4）
    static ConfigVarMap& GetDatas(){
        static ConfigVarMap s_datas;
        return s_datas;
    }

    // 因为读写锁应用的对象为静态变量，所以也需要使用静态成员函数获得读写锁
    static RWMutexType& GetMutex(){
        static RWMutexType s_mutex;
        return s_mutex;
    }

};


}