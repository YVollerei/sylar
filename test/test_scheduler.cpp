#include "../sylar/scheduler.h"
#include "../sylar/fiber.h"
#include "../sylar/thread.h"
#include "../sylar/log.h"
#include <unistd.h>


sylar::Logger::ptr g_logger = SYLAR_LOG_ROOT();


void test(){
    SYLAR_LOG_INFO(g_logger) << "-----test-----";
}




int main(){
    // caller线程负责初始化Scheduler、启动调度器、添加任务、停止调度器
    // 若use_caller为true，caller线程也会参与调度器调度
    sylar::Scheduler sc(3, true, "thread");
    sc.start();
    for(int i = 0; i < 10; ++i){
        sc.schedule(test);
    }
    sc.stop();


    return 0;
}
