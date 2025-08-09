#include "fiber.h"
#include "log.h"
#include "macro.h"
#include "config.h"
#include "scheduler.h"
#include <atomic>



namespace sylar{

static Logger::ptr g_logger = SYLAR_LOG_NAME("system");

// 使用atomic来保证对变量读写操作的原子性
// 全局跨线程的协程Id计数器
static std::atomic<uint64_t> s_fiber_id {0};
// 当前活跃的协程总数
static std::atomic<uint64_t> s_fiber_count {0};

// 本线程的当前运行协程
static thread_local Fiber* t_fiber = nullptr;
// 本线程的主协程
static thread_local Fiber::ptr t_thread_fiber = nullptr;
// 本线程的调度协程（可通过Scheduler::GetMainFiber获取）
// static thread_local Fiber::ptr t_scheduler_fiber = nullptr;


// 配置默认协程栈大小（独立栈）
static ConfigVar<uint32_t>::ptr g_fiber_stack_size = 
    Config::Lookup<uint32_t>("fiber.stack_size", 128 * 1024, "fiber stack size");


// 封装栈空间内存分配器
class MallocStackAllocator{
public:
    static void* Alloc(size_t size){
        return malloc(size);
    }

    static void Dealloc(void* vp, size_t size){
        free(vp);
    }
};
using StackAllocator = MallocStackAllocator;


// 构造线程的第一个协程（主协程）
Fiber::Fiber(){
    // 设置主协程状态为运行中
    m_state = RUNNING;
    SetThis(this);

    // 获取当前上下文（注意这里主协程没有分配栈空间）
    if(getcontext(&m_ctx)){
        SYLAR_ASSERT2(false, "getcontext");
    }

    m_id = 0;
    ++s_fiber_count;

    // SYLAR_LOG_DEBUG(g_logger) << "Fiber: main_fiber init";
}

// 有参构造
Fiber::Fiber(std::function<void()> cb, bool run_in_scheduler, size_t stacksize)
    : m_id(++s_fiber_id)
    , m_cb(cb)
    , m_runInScheduler(run_in_scheduler){
    ++s_fiber_count;
    // 分配栈空间
    m_stacksize = stacksize ? stacksize : g_fiber_stack_size->getValue();
    m_stack = StackAllocator::Alloc(m_stacksize);
    // 获取上下文
    if(getcontext(&m_ctx)){
        SYLAR_ASSERT2(false, "getcontext");
    }
    // 非对称协程，这里不使用uc_link设置后续上下文，而由协程调度器管理其跳转
    m_ctx.uc_link = nullptr;
    m_ctx.uc_stack.ss_sp = m_stack;
    m_ctx.uc_stack.ss_size = m_stacksize;

    makecontext(&m_ctx, MainFunc, 0);
}

// 析构函数
Fiber::~Fiber(){
    --s_fiber_count;

    // SYLAR_LOG_DEBUG(g_logger) << "~Fiber, fiber_id=" << m_id;
    if(m_stack){
        // 有分配栈空间，是普通协程
        // 只有处于 TERM / READY 的协程才能被析构
        SYLAR_ASSERT(m_state == TERM
                  || m_state == READY);
        // 释放分配的栈空间
        StackAllocator::Dealloc(m_stack, m_stacksize);
    } else {
        // 没有分配栈空间，是主协程
        // 主协程没有m_cb，且其状态应该为执行中
        SYLAR_ASSERT(!m_cb);
        SYLAR_ASSERT(m_state == RUNNING);
        // 主协程指针指向空
        if(this == t_fiber){
            SetThis(nullptr);
        }
    }
}

// 重置协程状态，复用协程栈空间
void Fiber::reset(std::function<void()> cb){
    SYLAR_ASSERT(m_stack);
    // 仅有不处于 RUNNING 的协程能被复用
    SYLAR_ASSERT(m_state != RUNNING); 

    m_cb = cb;
    if(getcontext(&m_ctx)){
        SYLAR_ASSERT2(false, "getcontext");
    }
    m_ctx.uc_link = nullptr;
    m_ctx.uc_stack.ss_sp = m_stack;
    m_ctx.uc_stack.ss_size = m_stacksize;

    makecontext(&m_ctx, &MainFunc, 0);
    m_state = READY;
}

// 将当前协程切换为运行状态（resume）
void Fiber::resume(){
    // 设置协程状态
    SYLAR_ASSERT(m_state == READY);
    SetThis(this);
    m_state = RUNNING;
    // 如果协程参与调度，则当前协程与调度协程进行交换，否则与主协程进行交换
    if(m_runInScheduler){
        // 与调度协程交换
        if(swapcontext(&(Scheduler::GetMainFiber()->m_ctx), &m_ctx)){
            SYLAR_ASSERT2(false, "swapcontext");
        };        
    } else {
        // 与主协程交换
        if(swapcontext(&(t_thread_fiber->m_ctx), &m_ctx)){
            SYLAR_ASSERT2(false, "swapcontext");
        };
    }
}

// 将当前协程切换至后台（yield）
void Fiber::yield(){
    SYLAR_ASSERT(m_state == RUNNING
              || m_state == TERM);
    SetThis(t_thread_fiber.get());
    // 设置状态，RUNNING->READY, TERM->TERM
    if(m_state != TERM){
        m_state = READY;
    }
    // 如果协程参与调度器调度，则与调度协程进行交换，否则与主协程进行交换
    if(m_runInScheduler){
        if(swapcontext(&m_ctx, &(Scheduler::GetMainFiber()->m_ctx))){
            SYLAR_ASSERT2(false, "swapcontext");
        }
    } else {
        if(swapcontext(&m_ctx, &(t_thread_fiber->m_ctx))){
            SYLAR_ASSERT2(false, "swapcontext");
        }
    }
}

// yield当前运行中协程
void Fiber::YieldFiber(){
    GetThis()->yield();
}


// 获取当前协程指针，可用于初始化主协程
Fiber::ptr Fiber::GetThis(){
    // 如果有运行中协程，则返回该协程
    if(t_fiber){
        return t_fiber->shared_from_this();
    }
    // 如果没有运行中协程，就初始化一个主协程并返回
    Fiber::ptr main_fiber(new Fiber);
    // 断言：主协程成功创建且成为运行中协程
    SYLAR_ASSERT(t_fiber == main_fiber.get());
    // 设置主协程
    t_thread_fiber = main_fiber;
    return t_fiber->shared_from_this();
}

// 设置本线程当前运行的协程
void Fiber::SetThis(Fiber* f){
    t_fiber = f;
}

// 获取当前协程ID
uint64_t Fiber::GetFiberId(){
    // return GetThis()->getId();
    if(t_fiber){
        return t_fiber->getId();
    }
    return 0;
}

// 返回当前协程总数
uint64_t Fiber::TotalFibers(){
    return s_fiber_count;
}

// 协程运行的入口函数
void Fiber::MainFunc(){
    Fiber::ptr cur = GetThis();
    SYLAR_ASSERT(cur);
    try{
        // 执行协程任务函数
        cur->m_cb();
        // 执行完成，防止悬空引用
        cur->m_cb = nullptr;
        // 设置状态为执行完成
        cur->m_state = TERM;
    } catch(std::exception& e) {
        SYLAR_LOG_ERROR(g_logger) << "Fiber Except: " << e.what()
            << " fiber_id=" << cur->getId() << std::endl
            << BacktraceToString();
    } catch(...){
        SYLAR_LOG_ERROR(g_logger) << "Fiber Except"
            << " fiber_id=" << cur->getId() << std::endl
            << BacktraceToString();
    }

    // m_cb 执行完毕后，让出执行权
    // 通过获取协程的 raw_ptr 来避免协程智能指针无法自动析构的问题
    auto raw_ptr = cur.get();
    cur.reset();
    // SYLAR_LOG_DEBUG(g_logger) << "MainFunc: raw_ptr yield";
    raw_ptr->yield();

    // 让出执行权后，协程不应该再返回这里
    SYLAR_ASSERT2(false, "Never reach fiber_id=" + std::to_string(raw_ptr->getId()));
}


}