#include "../sylar/fiber.h"
#include "../sylar/thread.h"
#include "../sylar/log.h"


sylar::Logger::ptr g_logger = SYLAR_LOG_ROOT();


void run_in_fiber(){
    SYLAR_LOG_INFO(g_logger) << "Fiber: begin, resume 1";
    sylar::Fiber::YieldFiber();
    SYLAR_LOG_INFO(g_logger) << "Fiber: resume 2";
    sylar::Fiber::YieldFiber();
    SYLAR_LOG_INFO(g_logger) << "Fiber: resume 3, fiber callback end";
    // 任务函数执行完成，在MainFunc中yield
}


void test_fiber(){
    SYLAR_LOG_INFO(g_logger) << "Main: begin";
    {
        // 初始化主协程
        sylar::Fiber::GetThis();
        sylar::Fiber::ptr fiber(new sylar::Fiber(run_in_fiber, false));
        fiber->resume();
        SYLAR_LOG_INFO(g_logger) << "Main: fiber yield 1";
        fiber->resume();
        SYLAR_LOG_INFO(g_logger) << "Main: fiber yield 2";
        fiber->resume();
        SYLAR_LOG_INFO(g_logger) << "Main: fiber yield 3";
    }
    SYLAR_LOG_INFO(g_logger) << "Main: end";
}

int main(){
    std::vector<sylar::Thread::ptr> thrs;
    for(int i = 0; i < 3; ++i){
        thrs.push_back(sylar::Thread::ptr(
                        new sylar::Thread(test_fiber, "name_"+std::to_string(i))));
    }

    for(auto& i : thrs){
        i->join();
    }
    return 0;
}