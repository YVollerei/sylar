#include "../sylar/log.h"
#include "../sylar/iomanager.h"

static sylar::Logger::ptr g_logger = SYLAR_LOG_ROOT();

static int timeout = 1000;
static sylar::Timer::ptr s_timer;
static sylar::Timer::ptr reset_timer;



void s_timer_callback() {
    SYLAR_LOG_INFO(g_logger) << "s_timer callback, timeout = " << timeout;
    timeout += 1000;
    if(timeout < 5000) {
        s_timer->reset(timeout, true, "s_timer");
    } else {
        SYLAR_LOG_INFO(g_logger) << "s_timer cancel";
        s_timer->cancel();
    }
}

void reset_timer_callback(){
    SYLAR_LOG_INFO(g_logger) << "reset_timer callback, reset s_timer";

    s_timer->reset(timeout, true, "reset_timer reset");
    reset_timer->reset(500, true, "reset_timer");
}

void test_timer() {
    sylar::IOManager iom;

    // 循环定时器
    s_timer = iom.addTimer(1000, s_timer_callback, true);

    // 测试reset功能，s_timer应该永不触发（reset_timer会重置s_timer）
    // reset_timer = iom.addTimer(500, reset_timer_callback, true);
    
    // 单次定时器
    iom.addTimer(500, []{
        SYLAR_LOG_INFO(g_logger) << "500ms timeout";
    });
    iom.addTimer(5000, []{
        SYLAR_LOG_INFO(g_logger) << "5000ms timeout";
    });
}

int main() {
    test_timer();

    SYLAR_LOG_INFO(g_logger) << "end";

    return 0;
}