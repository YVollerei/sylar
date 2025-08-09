#pragma once


#include <string>
#include <functional>
#include <memory>
#include <pthread.h>
#include "noncopyable.h"
#include "mutex.h"


namespace sylar{

class Thread: public Noncopyable{
public:
    using ptr = std::shared_ptr<Thread>;

    Thread(std::function<void()> cb, const std::string& name);

    ~Thread();

    pid_t getId() const { return m_id; }

    std::string getName() const { return m_name; }

    // 线程的join操作：阻塞等待线程执行完成
    void join();

    // 获取当前线程的指针
    static Thread* GetThis();

    // 获取当前线程的名称
    static std::string GetName();

    // 设置当前线程的名称
    static void SetName(const std::string& name);

    // 初始化线程属性并执行线程的任务函数
    static void* run(void* arg);

private:
    // 全局的线程id（内核态id）
    pid_t m_id = -1;
    // pthread返回的线程id标识（用户态id）
    pthread_t m_thread = 0;
    // 线程需要执行的任务函数
    std::function<void()> m_cb;
    // 线程名称
    std::string m_name;
    // 信号量
    Semaphore m_semaphore;
};




}