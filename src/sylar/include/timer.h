#pragma once

#include <set>
#include <vector>
#include <memory>
#include <functional>
#include "mutex.h"


namespace sylar{

class TimerManager;

class Timer: public std::enable_shared_from_this<Timer>{
    friend class TimerManager;

public:
    using ptr = std::shared_ptr<Timer>;

    // 取消定时器（将定时器从TimerManger中移除）
    bool cancel();

    // 刷新定时器的执行时间
    bool refresh();

    // 重置定时器事件
    bool reset(uint64_t ms, bool from_now);

private:
    // 私有的构造函数
    Timer(uint64_t ms, std::function<void()> cb, 
          TimerManager* manager, bool recurring);
    
    Timer(uint64_t next);

private:
    // 执行周期（毫秒）
    uint64_t m_ms = 0;
    // 精确的下一次执行的时间（下一次执行时间 = 当前时间 + m_ms）
    uint64_t m_next = 0;
    // 回调函数
    std::function<void()> m_cb;
    // 定时器管理器
    TimerManager* m_manager = nullptr;
    // 是否是循环定时器
    bool m_recurring = false;

private:
    // 用于比较定时器的仿函数
    struct Comparator{
        bool operator()(const Timer::ptr& lhs, const Timer::ptr& rhs) const;
    };
};


// Timer管理器
class TimerManager{
public:
    friend class Timer;

public:
    using RWMutexType = RWMutex;

    // 构造函数
    TimerManager();

    // 需要让IOManager继承，所以声明为虚析构函数
    virtual ~TimerManager();

    // 添加计时器
    Timer::ptr addTimer(uint64_t ms, std::function<void()> cb, 
                        bool recurring = false);

    // 添加条件定时器
    Timer::ptr addConditionTimer(uint64_t ms, std::function<void()> cb, 
                                 std::weak_ptr<void> weak_cond,
                                 bool recurring = false);

    // 获取到最近一个定时器执行还剩多少时间
    uint64_t getNextTimer();

    // 获取所有超时的定时器的回调函数，cbs为传出参数
    void listExpireCb(std::vector<std::function<void()>>& cbs);

    // 返回当前是否有定时器
    bool hasTimer();

protected:
    // 当有新的定时器加入m_timers头部时，执行该函数通知调度器
    virtual void onTimerInsertAtFront() = 0;

private:
    // 重载的addTimer，负责上锁并将timer加入m_timers中
    void addTimer(Timer::ptr timer);

    // 检查服务器时间是否发生回滚
    bool detectClockRollover(uint64_t now_ms);

private:
    // Mutex
    RWMutexType m_mutex;
    // 时间堆，使用set管理Timer，最早超时的定时器排在set头部
    std::set<Timer::ptr> m_timers;
    // 是否触发onTimerInsertAtFront，设置这个值的目的是防止频繁更新时反复调用函数
    bool m_tickled = false;
    // 上次执行时间(配合detectClockRollover判断服务器时间是否发生了回滚)
    uint64_t m_previousTime = 0;
};


}