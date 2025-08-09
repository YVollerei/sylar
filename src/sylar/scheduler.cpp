#include "scheduler.h"
#include "log.h"
#include "macro.h"
#include "util.h"
#include "hook.h"



namespace sylar{

static Logger::ptr g_logger = SYLAR_LOG_NAME("system");

// 当前线程的调度器，同一个调度器下的所有线程共享同一个实例
static thread_local Scheduler* t_scheduler = nullptr;
// 当前线程的调度协程，每个线程都独有一份
static thread_local Fiber* t_scheduler_fiber = nullptr;


// 构造函数，caller线程负责初始化Scheduler
Scheduler::Scheduler(size_t threads, bool use_caller, const std::string& name)
    : m_name(name)
    , m_useCaller(use_caller){
    
    SYLAR_ASSERT(threads > 0);
    Thread::SetName(m_name);

    if(use_caller){
        // caller线程作为工作线程
        // 初始化caller线程的 <主协程> ，由于caller线程参与了调度，线程数-1
        Fiber::GetThis();
        --threads;

        // 断言：主线程之前不存在调度器
        SYLAR_ASSERT(GetThis() == nullptr);
        t_scheduler = this;

        // 初始化一个属于caller线程的 <调度协程>（m_rootFiber）
        m_rootFiber.reset(new Fiber(std::bind(&Scheduler::run, this), false));
        t_scheduler_fiber = m_rootFiber.get();

        // 初始化caller线程的线程相关属性(m_rootThread)
        m_rootThread = GetThreadId();
        m_threadIds.push_back(m_rootThread);
    } else {
        // caller线程不作为工作线程
        m_rootThread = -1;
    }
    m_threadCount = threads;
    // SYLAR_LOG_DEBUG(g_logger) << "Scheduler::Scheduler() success!";
}

// 析构函数
Scheduler::~Scheduler(){
    // SYLAR_LOG_DEBUG(g_logger) << "Scheduler::~Scheduler()";
    // 调度器必须标记为正在停止才能析构
    SYLAR_ASSERT(m_stopping);
    if(t_scheduler == GetThis()){
        // 防止悬空指针
        t_scheduler = nullptr;
    }
}

// 返回当前协程调度器
Scheduler* Scheduler::GetThis(){
    return t_scheduler;
}

// 返回当前协程调度器的调度协程
Fiber* Scheduler::GetMainFiber(){
    return t_scheduler_fiber;
}

// 启动线程池与协程调度器
void Scheduler::start(){
    // SYLAR_LOG_DEBUG(g_logger) << "Scheduler::start()";
    MutexType::Lock lock(m_mutex);
    if(m_stopping){
        SYLAR_LOG_ERROR(g_logger) << "Schduler is stopped";
        return;
    }
    // 断言：线程池为空
    SYLAR_ASSERT(m_threads.empty());
    // 预先分配vector空间，减少push_back成本
    m_threads.resize(m_threadCount);
    for(size_t i = 0; i < m_threadCount; ++i){
        // 非caller线程中，以线程入口函数作为调度协程
        m_threads[i].reset(new Thread(std::bind(&Scheduler::run, this),
                                      m_name + "_" + std::to_string(i)));
        // Thread类构造的信号量机制，保证了这里线程一定已经运行起来了，所以能获取到线程id
        m_threadIds.push_back(m_threads[i]->getId());
    }
    // SYLAR_LOG_DEBUG(g_logger) << "Scheduler start() success, init < " << m_threadCount << " > threads";
}


// 当前调度器是否已停止
bool Scheduler::stopped(){
    MutexType::Lock lock(m_mutex);
    // 只有当调度器标记为正在停止 && 任务队列中没有任务 && 没有活跃线程，调度器才算完全停止
    return m_stopping && m_tasks.empty() && (m_activeThreadCount == 0);
}

// 唤醒线程
void Scheduler::tickle(){
    // Scheduler类中没有tickle的实现，需要其派生类来覆写
    // SYLAR_LOG_DEBUG(g_logger) << "Scheduler::tickle()";
}


// 停止线程池与协程调度器，等待所有调度任务执行完毕后返回
void Scheduler::stop(){
    // SYLAR_LOG_DEBUG(g_logger) << "Scheduler::stop()";
    // 如果调度器已经停止了，就不需要再进行stop操作了
    if(stopped()){
        return;
    }
    m_stopping = true;

    // 如果use_caller，那么只能由caller线程发起stop操作
    if(m_useCaller){
        SYLAR_ASSERT(GetThis() == this);
    } else {
        SYLAR_ASSERT(GetThis() != this);
    }

    // 通知所有线程（包括主线程与所有调度线程）
    for(size_t i = 0; i < m_threadCount; ++i){
        tickle();
    }
    if(m_useCaller){
        tickle();
    }

    // use_caller情况下，caller线程的调度协程与主协程切换，caller线程也参与到调度中
    // 等待调度协程执行完成后再返回主协程
    if(m_useCaller){
        m_rootFiber->resume();
        // SYLAR_LOG_DEBUG(g_logger) << "m_rootFiber end";
    }

    // 回收线程池资源
    std::vector<Thread::ptr> thrs;
    {
        MutexType::Lock lock(m_mutex);
        // 通过swap减少智能指针引用
        thrs.swap(m_threads);
    }
    for(auto& thr : thrs){
        thr->join();
    }
}

// 没有任务时，线程执行idle协程
void Scheduler::idle(){
    // Scheduler基类的idle在调度器未停止时直接执行yield操作
    // SYLAR_LOG_DEBUG(g_logger) << "Scheduler::idle(), stopped(): " << (stopped() ? "yes" : "no");
    while(!stopped()){
        Fiber::YieldFiber();
    }
}


void Scheduler::run(){
    // 启用hook
    set_hook_enable(true);

    // 1.初始化非caller线程的协程调度器和调度协程
    if(GetThreadId() != m_rootThread){
        t_scheduler = this;
        // 非caller线程的主协程作为调度协程
        t_scheduler_fiber = Fiber::GetThis().get();
    }

    // idle协程
    Fiber::ptr idle_fiber(new Fiber(std::bind(&Scheduler::idle, this)));
    // 封装函数对象的协程
    Fiber::ptr cb_fiber = nullptr;

    ScheduleTask task;
    while(true){
        task.reset();
        bool tickle_me = false;     // 是否需要通知其他线程
        {
            // 2.遍历任务队列
            MutexType::Lock lock(m_mutex);
            auto it = m_tasks.begin();
            while(it != m_tasks.end()){
                // 如果任务未指定线程id，或任务指定的线程为本线程时，线程可以取出该任务执行
                if((it->thread != -1) && (it->thread != GetThreadId())){
                    // 任务指定的线程不是本线程，需要通知其他线程来执行
                    tickle_me = true;
                    ++it;
                    continue;
                }

                // 3. 找到了一个本线程可执行的任务，取出该任务
                // 断言：该任务必须有可供执行的协程类或函数对象
                SYLAR_ASSERT(it->fiber || it->cb);

                // [BUG FIX]: hook IO相关的系统调用时，在检测到IO未就绪的情况下，会先添加对应的读写事件，再yield当前协程，等IO就绪后再resume当前协程
                // 多线程高并发情境下，有可能发生刚添加事件就被触发的情况，如果此时当前协程还未来得及yield，则这里就有可能出现协程状态仍为RUNNING的情况
                // 这里简单地跳过这种情况，以损失一点性能为代价，否则整个协程框架都要大改
                if(it->fiber && it->fiber->getState() == Fiber::RUNNING) {
                    ++it;
                    continue;
                }


                task = *it;
                m_tasks.erase(it++);
                // 本线程准备开始执行任务，活跃线程数+1
                ++m_activeThreadCount;
                // 线程获取到一个任务就退出循环
                break;
            }
            // 如果任务队列中还有任务，则通知一下其他线程
            tickle_me |= (it != m_tasks.end());
        }

        if(tickle_me){
            tickle();
        }

        // 4. 执行任务
        if(task.fiber){
            // 如果任务是协程类，对其resume
            task.fiber->resume();
            // resume返回，可能协程执行完毕了也可能中途yield了，都算其执行完毕，活跃线程数-1
            --m_activeThreadCount;
            task.reset();
        } else if(task.cb){
            // 如果任务是函数对象，先将其包装成协程类，再resume
            if(cb_fiber){
                // 复用协程栈
                cb_fiber->reset(task.cb);
            } else {
                cb_fiber.reset(new Fiber(task.cb));
            }
            cb_fiber->resume();
            --m_activeThreadCount;
            cb_fiber.reset();
            task.reset();
        } else {
            // 只有任务队列为空才会到达此分支，此时调度idle协程即可
            // 正常情况下idle协程会反复resume与yield而不会终止。如果idle终止，说明调度器已经停止了
            if(idle_fiber->getState() == Fiber::TERM){
                // ---循环出口---: 调度器已经停止，退出调度循环
                // SYLAR_LOG_DEBUG(g_logger) << "Idle fiber term, Scheduler stopped";
                break;
            }
            ++m_idleThreadCount;
            idle_fiber->resume();
            --m_idleThreadCount;
        }
    }
}





}