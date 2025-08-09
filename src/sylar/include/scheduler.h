#pragma once

#include <memory>
#include <vector>
#include <list>
#include <string>
#include <functional>
#include <atomic>
#include "thread.h"
#include "fiber.h"
#include "mutex.h"


namespace sylar{

class Scheduler{
public:
    using ptr = std::shared_ptr<Scheduler>;
    using MutexType = Mutex;

    // 构造函数
    Scheduler(size_t threads = 1, bool use_caller = true, const std::string& name = "");

    // 析构函数
    virtual ~Scheduler();

    // 返回调度器名称
    const std::string& getName() const { return m_name; }

    // 返回当前协程调度器
    static Scheduler* GetThis();

    // 返回当前协程调度器的调度协程
    static Fiber* GetMainFiber();

    // 启动线程池与协程调度器
    void start();

    // 停止线程池与协程调度器，等待所有调度任务执行完毕后返回
    void stop();

    // 逐个或批量地将调度任务加入任务队列
    // thread: 指定调度线程的id
    template<typename FiberOrCb> 
    void schedule(FiberOrCb f, int thread = -1){
        bool need_tickle = false;
        {
            MutexType::Lock lock(m_mutex);
            need_tickle = scheduleNoLock(f, thread);
        }

        if(need_tickle){
            tickle();
        }
    }

    template<typename InputIterator> 
    void schedule(InputIterator begin, InputIterator end){
        bool need_tickle = false;
        {
            MutexType::Lock lock(m_mutex);
            while(begin != end){
                // -注意这里的&*begin，传递的是一个任务的指针
                need_tickle = scheduleNoLock(&*begin, -1) || need_tickle;
                ++begin;
            }
        }

        if(need_tickle){
            tickle();
        }
    }

private:
    // 将单个任务加入任务队列（无锁），返回值表示是否通知所有线程
    // 接收的任务可以是协程类或函数对象，可以指定调度的线程
    template<class FiberOrCb>
    bool scheduleNoLock(FiberOrCb fc, int thread = -1){
        // 如果任务队列为空，则通知所有线程有新任务加入
        bool need_tickle = m_tasks.empty();
        ScheduleTask task(fc, thread);
        if(task.cb || task.fiber){
            m_tasks.push_back(task);
        }

        // 以下编译器会抛出warning（如fc为一个lambda时）
        // if(fc){
        //     m_tasks.emplace_back(fc, thread);
        // }
        return need_tickle;
    }


protected:
    // 唤醒线程
    virtual void tickle();

    // 当前调度器是否已停止
    virtual bool stopped();

    // 空闲线程运行idle协程
    virtual void idle();    

    // 设置当前的协程调度器
    // void setThis();
 
    // 所有工作线程的入口函数，执行调度协程的功能
    void run();

    // 返回是否有闲置的线程
    bool hasIdleThread() const { return m_idleThreadCount > 0; }

private:
    // 任务结构体，任务可以是一个协程类或一个函数对象
    struct ScheduleTask{
        // 协程类
        Fiber::ptr fiber;
        // 函数对象
        std::function<void()> cb;
        // 可以指定调度的线程
        int thread;

        // 几个构造函数
        ScheduleTask(Fiber::ptr f, int thr)
            : fiber(f)
            , thread(thr){
        }

        ScheduleTask(Fiber::ptr* f, int thr)
            : thread(thr){
            // 使用swap来避免引用计数问题
            fiber.swap(*f);
        }

        ScheduleTask(std::function<void()> f, int thr)
            : cb(f)
            , thread(thr){
        }

        ScheduleTask(std::function<void()>* f, int thr)
            : thread(thr){
            // 使用swap来避免引用计数问题
            cb.swap(*f);
        }

        // 无参构造
        ScheduleTask()
            : thread(-1){
        }

        // 重置数据
        void reset(){
            fiber = nullptr;
            cb = nullptr;
            thread = -1;
        }
    };

private:
    // Mutex
    MutexType m_mutex;
    // 参与本调度器调度的线程池
    std::vector<Thread::ptr> m_threads;
    // 任务队列
    std::list<ScheduleTask> m_tasks;
    // 调度器名称
    std::string m_name;

    // 工作线程的数量（不包括caller线程）
    size_t m_threadCount = 0;
    // 活跃线程数
    std::atomic<size_t> m_activeThreadCount = {0};
    // 空闲线程数
    std::atomic<size_t> m_idleThreadCount = {0};
    // 参与调度的线程id
    std::vector<int> m_threadIds;

    // caller线程是否作为工作线程
    bool m_useCaller;
    // caller线程作为工作线程时，caller线程的调度协程
    Fiber::ptr m_rootFiber;
    // caller线程作为工作线程时，caller线程的线程id
    int m_rootThread = 0;

    // 是否正在停止
    bool m_stopping = false;
};






}