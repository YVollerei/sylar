#include "util.h"
#include "log.h"
#include <unistd.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <sstream>


static sylar::Logger::ptr g_logger = SYLAR_LOG_NAME("system");

namespace sylar{


pid_t GetThreadId(){
    // return pthread_self();
    // syscall(SYS_gettid)返回一个系统范围内唯一的线程id
    return syscall(SYS_gettid);
}


std::string GetThreadName(){
    return Thread::GetName();
}



uint64_t GetFiberId(){
    return sylar::Fiber::GetFiberId();
}

// 获取当前调用栈信息
void Backtrace(std::vector<std::string> &bt, int size, int skip){
    void** buffer = (void**)malloc(sizeof(void*) * size);
    // 获取函数调用栈地址
    size_t s = ::backtrace(buffer, size);
    // 将函数栈地址转换为描述函数调用信息的字符串
    char** strings = backtrace_symbols(buffer, s);  
    if(strings == NULL){
        SYLAR_LOG_ERROR(g_logger) << "backtrace_symbols error";
        free(buffer);
        free(strings);
        return;
    }

    for(size_t i = skip; i < s; ++i){
        bt.push_back(strings[i]);
    }

    free(buffer);
    free(strings);
};

// 获取当前调用栈信息的字符串
std::string BacktraceToString(int size, const std::string& prefix, int skip){
    std::vector<std::string> bt;
    Backtrace(bt, size, skip);
    std::stringstream ss;
    for(auto& s : bt){
        ss << prefix << s << std::endl;
    }
    return ss.str();
};


// 获取当前时间（毫秒）
uint64_t GetCurrentMs(){
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec * 1000ul + tv.tv_usec / 1000;
}

// 获取当前时间（微秒）
uint64_t GetCurrentUs(){
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec * 1000 * 1000ul + tv.tv_usec;
}


}