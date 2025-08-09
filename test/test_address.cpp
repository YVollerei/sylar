#include "../sylar/address.h"
#include "../sylar/log.h"
#include <map>
#include <string>


sylar::Logger::ptr g_logger = SYLAR_LOG_ROOT();

void test_iface(){
    std::multimap<std::string, std::pair<sylar::Address::ptr, uint32_t>> res;
    bool v = sylar::Address::GetInterfaceAddresses(res);
    if(!v){
        SYLAR_LOG_INFO(g_logger) << "GetInterfaceAddresses fail";
        return;
    }

    for(auto& i : res){
        SYLAR_LOG_INFO(g_logger) << i.first << " - " << i.second.first->toString() 
                                 << " - " << i.second.second;
    }
}



int main(){

    test_iface();

    return 0;
}
