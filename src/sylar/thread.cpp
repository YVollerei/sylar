#include "thread.h"
#include "log.h"
#include "util.h"


namespace sylar{

static Logger::ptr g_logger = SYLAR_LOG_NAME("system");

// thread_local static变量：static 变量变为线程局部存储变量，每个线程有独立的实例
// t_thread：为每个线程提供一个指向当前 Thread 对象的指针，
//           便于在全局范围内访问与当前线程关联的 Thread 实例，而无需显式传递线程实例
static thread_local Thread* t_thread = nullptr;
static thread_local std::string t_thread_name = "UNKNOW";


// GetThis、GetName：两个接口，使得无须访问线程对象就能获取到当前线程的属性
Thread* Thread::GetThis(){
    return t_thread;
}
std::string Thread::GetName(){
    return t_thread_name;
}

void Thread::SetName(const std::string& name){
    if(name.empty()){
        return;
    }
    // 如果当前线程已经创建成功，就设置其name
    if(t_thread){
        t_thread->m_name = name;
    }
    // 设置全局的线程name值
    t_thread_name = name;
}


Thread::Thread(std::function<void()> cb, const std::string& name)
    : m_cb(cb)
    , m_name(name){
    if(name.empty()){
        m_name = "UNKNOW";
    }
    // pthread_create：创建线程，创建成功返回0
    //  通过传递 this 指针，可以在新线程的上下文中访问调用 Thread 的当前实例对象，
    //  从而允许线程函数 run() 操作该对象的成员变量和成员函数
    int rt = pthread_create(&m_thread, nullptr, &Thread::run, this);
    if(rt){
        SYLAR_LOG_ERROR(g_logger) << "pthread_create fail, errnum=" << rt
                                  << " name=" << name;
        throw std::logic_error("pthread_create error");
    }
    // 阻塞信号量，等待run()中线程初始化完成
    m_semaphore.wait();
}

Thread::~Thread(){
    // 对当前线程进行detach
    if(m_thread){
        pthread_detach(m_thread);
    }
}


void Thread::join(){
    if(m_thread){
        // 对当前线程执行join
        int rt = pthread_join(m_thread, nullptr);
        if(rt){
            SYLAR_LOG_ERROR(g_logger) << "pthread_joib fail, errnum=" << rt
                                    << " name=" << m_name;
            throw std::logic_error("pthread_join error");            
        }
        // 重置m_thread
        m_thread = 0;        
    }
}

// run()：初始化线程属性并执行线程的任务函数
void* Thread::run(void* arg){
    // pthread_create中，run接收一个this，即Thread*参数
    Thread* thread = (Thread*)arg;

    // 初始化当前线程的属性并绑定到线程局部存储
    t_thread = thread;
    t_thread_name = thread->m_name;
    thread->m_id = sylar::GetThreadId();

    // pthread_setname_np：设置线程名称，只取m_name的前15个字符（Linux 限制线程名称最长为 16 字符，包括末尾'\0'）
    pthread_setname_np(pthread_self(), thread->m_name.substr(0, 15).c_str());

    // 将线程的任务回调函数移动到局部变量 cb，避免线程对象中的 m_cb 被多线程并发访问
    std::function<void()> cb;
    cb.swap(thread->m_cb);

    // 线程初始化完成后对信号量解锁
    thread->m_semaphore.notify();

    // 执行任务函数
    cb();

    return 0;
}




}