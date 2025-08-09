#include <iostream>
#include "../sylar/log.h"
#include "../sylar/config.h"

sylar::ConfigVar<int>::ptr g_int_value_config = 
    sylar::Config::Lookup<int>("system.port", 8080, "system port");

sylar::ConfigVar<std::vector<int> >::ptr g_int_vec_value_config =
    sylar::Config::Lookup("system.int_vec", std::vector<int>{1, 2}, "system int vector");

sylar::ConfigVar<std::list<int> >::ptr g_int_list_value_config =
    sylar::Config::Lookup("system.int_list", std::list<int>{1, 2}, "system int list");

sylar::ConfigVar<std::set<int> >::ptr g_int_set_value_config =
    sylar::Config::Lookup("system.int_set", std::set<int>{1, 2}, "system int set");

sylar::ConfigVar<std::unordered_set<int> >::ptr g_int_uset_value_config =
    sylar::Config::Lookup("system.int_uset", std::unordered_set<int>{1, 2}, "system int unordered_set");

sylar::ConfigVar<std::map<std::string, int> >::ptr g_str_int_map_value_config =
    sylar::Config::Lookup("system.str_int_map", std::map<std::string, int>{{"k",2}}, "system str int map");

sylar::ConfigVar<std::unordered_map<std::string, int> >::ptr g_str_int_umap_value_config =
    sylar::Config::Lookup("system.str_int_umap", std::unordered_map<std::string, int>{{"k",2}}, "system str int map");


// 打印Yaml节点（参数中level用于控制缩进）
void print_yaml(const YAML::Node& node, int level){
    if(node.IsScalar()){
        // Scalar：简单类型
        SYLAR_LOG_INFO(SYLAR_LOG_ROOT()) << std::string(level * 4, ' ')
            << node.Scalar() << " - " << node.Type();
    } else if(node.IsNull()) {
        SYLAR_LOG_INFO(SYLAR_LOG_ROOT()) << std::string(level * 4, ' ')
            << "Null - " << node.Type();
    } else if(node.IsMap()) {
        for(auto& it : node){
            // 输出键
            SYLAR_LOG_INFO(SYLAR_LOG_ROOT()) << std::string(level * 4, ' ')
                << it.first << " - " << it.first.Type();
            // 输出值
            print_yaml(it.second, level + 1);
        }
    } else if(node.IsSequence()) {
        for(size_t i = 0; i < node.size(); ++i){
            // 输出索引
            SYLAR_LOG_INFO(SYLAR_LOG_ROOT()) << std::string(level * 4, ' ')
                << "Sequence " << i;
            // 输出值
            print_yaml(node[i], level + 1);
        }
    }
}


void test_yaml_stl(){
    SYLAR_LOG_INFO(SYLAR_LOG_ROOT()) << "before: " << g_int_value_config->toString();

#define XX(g_var, name, prefix) \
    { \
        auto& c = g_var->getValue(); \
        for(const auto& i : c){ \
            SYLAR_LOG_INFO(SYLAR_LOG_ROOT()) << #prefix " " #name " " << i; \
        } \
    }

#define XXM(g_var, name, prefix) \
    { \
        auto& c = g_var->getValue(); \
        for(const auto& i : c){ \
            SYLAR_LOG_INFO(SYLAR_LOG_ROOT()) << #prefix " " #name " " \
                << "Key: " << i.first << "; Value: " << i.second; \
        } \
    }

    XX(g_int_vec_value_config, int_vec, before:);
    XX(g_int_list_value_config, int_list, before:);
    XX(g_int_set_value_config, int_set, before:);
    XX(g_int_uset_value_config, int_uset, before:);
    XXM(g_str_int_map_value_config, str_int_map, before:);
    XXM(g_str_int_umap_value_config, str_int_umap, before:);

    YAML::Node root = YAML::LoadFile("/home/yu/proj/Sylar/mySylar/bin/conf/test.yml");
    sylar::Config::LoadFromYaml(root);
    // print_yaml(root, 0);

    XX(g_int_vec_value_config, int_vec, after:);
    XX(g_int_list_value_config, int_list, after:);
    XX(g_int_set_value_config, int_set, after:);
    XX(g_int_uset_value_config, int_uset, after:);
    XXM(g_str_int_map_value_config, str_int_map, after:);
    XXM(g_str_int_umap_value_config, str_int_umap, after:);


#undef XX
#undef XXM
}


// 一个自定义类
class Person{
public:
    Person(const std::string& name = "", int age = 0, bool sex = false)
        : m_name(name), m_age(age), m_sex(sex){
    }

    std::string toString() const {
        std::stringstream ss;
        ss << "[Person: name=" << m_name << ", age=" << m_age << ", sex=" << (m_sex ? "female" : "male") << "]";
        return ss.str();
    }

    std::string getName() const { return m_name; }
    int getAge() const { return m_age; }
    bool getSex() const { return m_sex; }

    bool operator==(const Person& oth) const {
        return m_name == oth.m_name
            && m_age == oth.m_age
            && m_sex == oth.m_sex;
    }

private:
    std::string m_name;
    int m_age;
    bool m_sex;
};

// 定义Person类的Lexical_cast偏特化版本，使得配置系统支持该自定义类型
namespace sylar{

// Yaml字符串 -> Person类
template<>
class Lexical_cast<std::string, Person>{
public:
    Person operator()(const std::string& val){
        YAML::Node node = YAML::Load(val);
        Person p(node["name"].as<std::string>(),
                 node["age"].as<int>(),
                 node["sex"].as<bool>());
        return p;
    }
};

// Person类 -> Yaml字符串
template<>
class Lexical_cast<Person, std::string>{
public:
    std::string operator()(const Person& val){
        YAML::Node node(YAML::NodeType::Map);
        node["name"] = val.getName();
        node["age"] = val.getAge();
        node["sex"] = val.getSex();
        std::stringstream ss;
        ss << node;
        return ss.str();
    }
};

}

sylar::ConfigVar<Person>::ptr g_person_config = 
    sylar::Config::Lookup("class.person", Person("y", 0, false), "Person class");

// 测试自定义类与STL的嵌套
sylar::ConfigVar<std::map<std::string, Person>>::ptr g_person_map_config = 
    sylar::Config::Lookup("class.persons", std::map<std::string, Person>({{"nobody", Person()}}), "Person class map");


void test_yaml_class(){
#define XX_P(g_var, prefix) \
    { \
        const auto& p = g_var->getValue(); \
        SYLAR_LOG_INFO(SYLAR_LOG_ROOT()) << #prefix " class person: " << p.toString(); \
    }

#define XX_PM(g_var, prefix) \
    {   \
        const auto& mp = g_var->getValue(); \
        for(auto& i : mp){ \
            SYLAR_LOG_INFO(SYLAR_LOG_ROOT()) << #prefix " " << i.first << " info: " << i.second.toString(); \
        } \
    }

    XX_P(g_person_config, before);
    XX_PM(g_person_map_config, before);

    // 测试回调函数
    g_person_config->addListener([](const Person& oldVal, const Person& newVal){
        SYLAR_LOG_INFO(SYLAR_LOG_ROOT()) << "\tTest Callback - Old value: " << oldVal.toString();
        SYLAR_LOG_INFO(SYLAR_LOG_ROOT()) << "\tTest Callback - New value: " << newVal.toString();
    });

    YAML::Node root = YAML::LoadFile("/home/yu/proj/Sylar/mySylar/bin/conf/test.yml");
    sylar::Config::LoadFromYaml(root);

    XX_P(g_person_config, after);
    XX_PM(g_person_map_config, after);

#undef XX_P
#undef XX_PM
}


void test_log_config(){
    YAML::Node root = YAML::LoadFile("/home/yu/proj/Sylar/mySylar/bin/conf/log.yml");
    sylar::Config::LoadFromYaml(root);

    sylar::Logger::ptr logger = SYLAR_LOG_NAME("system");
    // 将LogManager中的所有Logger反序列化为Yaml string
    SYLAR_LOG_INFO(logger) << "Yaml string:\n" << sylar::LoggerMgr::GetInstance()->toYamlString();
}



int main(){
    // test_yaml_stl();
    // test_yaml_class();
    test_log_config();


    std::cout << "hello yml config!" << std::endl;
}