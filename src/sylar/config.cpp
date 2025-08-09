#include "config.h"
#include <list>
#include <sstream>



namespace sylar{


ConfigVarBase::ptr Config::LookupBase(const std::string& name){
    auto it = GetDatas().find(name);
    return (it == GetDatas().end()) ? nullptr : it->second;
}


// 将Yaml的树结果拍平为list
//  ·prefix：配置项名称的前缀
//  ·output：传出参数
static void ListAllMember(const std::string& prefix,
                          const YAML::Node& node,
                          std::list<std::pair<std::string, const YAML::Node>>& output){
    if(prefix.find_first_not_of("1234567890._abcdefghijklmnopqrstuvwxyz")
        != std::string::npos){
        SYLAR_LOG_ERROR(SYLAR_LOG_ROOT()) << "Lookup name invalid: " << prefix;
        throw std::invalid_argument(prefix);
    }

    output.push_back(std::make_pair(prefix, node));

    if(node.IsMap()){
        // 递归地处理map
        for(auto& it : node){
            ListAllMember(prefix.empty() ? it.first.Scalar() : prefix + "." + it.first.Scalar(),
                          it.second, output);
        }
    }
}


// 从Yaml中导入配置
void Config::LoadFromYaml(const YAML::Node& root){
    // 将Yaml的树状结构拍平为list（方便遍历）
    // <name, yaml_node>
    std::list<std::pair<std::string, const YAML::Node>> all_nodes;
    ListAllMember("", root, all_nodes);

    // 遍历Yaml，逐个解析配置项
    for(auto& item : all_nodes){
        std::string key = item.first;
        if(key.empty()){
            continue;
        }

        // 将键转换为全小写
        std::transform(key.begin(), key.end(), key.begin(), ::tolower);
        // std::cout << key << std::endl;

        // 在Config容器中查找一项配置项var（只查找注册过的配置项，如果没有找到不会自动添加配置项）
        ConfigVarBase::ptr var = LookupBase(item.first);
        // 从字符串获取配置项var的值
        if(var){
            if(item.second.IsScalar()){
                var->fromString(item.second.Scalar());
            } else {
                std::stringstream ss;
                ss << item.second;
                // ss.str()为Yaml格式的字符串，交给fromString来解析
                var->fromString(ss.str());
            }
        }
    }
}


void Config::Visit(std::function<void(ConfigVarBase::ptr)> cb){
    RWMutexType::ReadLock lock(GetMutex());
    auto& mp = GetDatas();
    for(auto& i : mp){
        cb(i.second);
    }
}





}