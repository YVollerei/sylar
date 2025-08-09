#pragma once

#include <vector>
#include <memory>
#include <functional>
#include <atomic>
#include <sys/epoll.h>
#include "scheduler.h"
#include "mutex.h"
#include "fiber.h"
#include "timer.h"


namespace sylar{

class IOManager: public Scheduler, public TimerManager{
public:
    using ptr = std::shared_ptr<IOManager>;
    using RWMutexType = RWMutex;

    // 事件类型，只分为读写两类
    enum Event{
        // 无事件
        NONE = 0x0,
        // 读事件
        READ = 0x1,     // 对应EPOLLIN
        // 写事件
        WRITE = 0x4     // 对应EPOLLOUT
    };

private:
    // socket fd的上下文类
    // fd上下文三元组（fd值-事件类型-回调函数）
    struct FdContext{
        using MutexType = Mutex;
        // 事件上下文，主要包括事件的回调函数或回调协程
        struct EventContext{
            // 执行事件回调的调度器
            Scheduler* scheduler = nullptr;
            // 事件回调协程
            Fiber::ptr fiber;
            // 事件回调函数
            std::function<void()> cb;
        };

        // 返回事件上下文
        EventContext& getEventContext(Event event);

        // 重置事件上下文
        void resetEventContext(EventContext& ctx);

        // 触发事件
        void triggerEvent(Event evnet);

        // 读事件上下文
        EventContext readCtx;
        // 写事件上下文
        EventContext writeCtx;
        // fd值
        int fd = 0;
        // 事件类型
        Event events = NONE;
        // Mutex
        MutexType mutex;
    };

public:
    // 构造函数
    IOManager(size_t threads = 1, bool use_caller = true, const std::string& name = "");

    // 析构函数
    ~IOManager();

    // 添加事件（接受fd三元组）
    int addEvent(int fd, Event event, std::function<void()> cb = nullptr);

    // 删除事件
    bool delEvent(int fd, Event event);

    // 取消事件(如果事件注册了回调，则会进行一次回调事件)
    bool cancelEvent(int fd, Event event);

    // 取消指定fd下的所有事件
    bool cancelAll(int fd);

    // 返回当前IO调度器
    static IOManager* GetThis();


protected:
    // 通知调度器有任务需要调度
    virtual void tickle() override;

    // 当前调度器是否已停止
    virtual bool stopped() override;

    // idle协程执行epoll_wait
    virtual void idle() override;

    // 如果有Timer插入头部，则调用tickle进行唤醒
    virtual void onTimerInsertAtFront() override;

private:
    // 重新设置m_fdContext数组的大小
    void contextResize(size_t size);


private:
    // epoll socket
    int m_epfd = 0;
    
    // pipe socket（用于tickle）
    int m_pipefds[2];

    // 当前等待执行的IO事件数量
    std::atomic<size_t> m_pendingEventCount = {0};

    // Mutex
    RWMutexType m_mutex;
    
    // 管理事件上下文的容器
    std::vector<FdContext*> m_fdContexts;
};



}