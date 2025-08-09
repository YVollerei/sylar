#include "../sylar/thread.h"
#include "../sylar/log.h"
#include "../sylar/mutex.h"
#include "../sylar/config.h"
#include <vector>


sylar::RWMutex s_mutex;

static sylar::Logger::ptr g_logger = SYLAR_LOG_NAME("root");

int count = 0;

void func1(){
    SYLAR_LOG_INFO(g_logger) << "name: " << sylar::Thread::GetName()
                             << " this->name: " << sylar::Thread::GetThis()->getName()
                             << " id: " << sylar::GetThreadId()
                             << " this.id: " << sylar::Thread::GetThis()->getId();

    for(int i = 0; i < 10000; ++i){
        // sylar::RWMutex::ReadLock lock(s_mutex);
        // 上局部写锁
        sylar::RWMutex::WriteLock lock(s_mutex);
        ++count;
    }
}


void func2(){
    while(true){
        SYLAR_LOG_INFO(g_logger) << "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx";
    }
}


int main(){
    // 载入配置文件，将log写入mutex.txt中
    YAML::Node root = YAML::LoadFile("/home/yu/proj/Sylar/mySylar/bin/conf/log_thread.yml");
    // YAML::Node root = YAML::LoadFile("/home/yu/proj/Sylar/mySylar/bin/conf/test.yml");
    sylar::Config::LoadFromYaml(root);

    SYLAR_LOG_INFO(g_logger) << "Thread test begin";
    std::vector<sylar::Thread::ptr> thrs;
    for(int i = 0; i < 3; ++i){
        sylar::Thread::ptr thr(new sylar::Thread(&func1, "name_"+std::to_string(i)));
        thrs.push_back(thr);
    }

    for(auto& thr : thrs){
        thr->join();
    }

    SYLAR_LOG_INFO(g_logger) << "Thread test end, count=" << count;

    sylar::Config::Visit([](sylar::ConfigVarBase::ptr val){
        SYLAR_LOG_INFO(SYLAR_LOG_ROOT()) << "name=" << val->getName()
                << " description=" << val->getDescription()
                << " typename=" << val->getTypename(); 
    });

    return 0;
}