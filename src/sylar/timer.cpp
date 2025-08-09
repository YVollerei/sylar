#include "timer.h"
#include "util.h"




namespace sylar{

// 私有的构造函数，只能由TimerManager创建Timer
Timer::Timer(uint64_t ms, std::function<void()> cb, 
        TimerManager* manager, bool recurring)
        : m_ms(ms)
        , m_cb(cb)
        , m_manager(manager)
        , m_recurring(recurring){
    m_next = GetCurrentMs() + m_ms;
}

Timer::Timer(uint64_t next)
    : m_next(next){
}

// 取消定时器（将定时器从TimerManger中移除）
bool Timer::cancel(){
    TimerManager::RWMutexType::WriteLock lock(m_manager->m_mutex);
    // 有回调函数，说明Timer未被移除
    if(m_cb){
        m_cb = nullptr;
        auto it = m_manager->m_timers.find(shared_from_this());
        m_manager->m_timers.erase(it);
        return true;
    }
    return false;
}

// 刷新定时器的执行时间
bool Timer::refresh(){
    // 刷新定时器事件（从TimerManager中移除，更新后再加入）
    TimerManager::RWMutexType::WriteLock lock(m_manager->m_mutex);
    if(!m_cb){
        // 没有回调函数，说明Timer已经被移除了
        return false;
    }
    // 删除
    auto it = m_manager->m_timers.find(shared_from_this());
    if(it == m_manager->m_timers.end()){
        return false;
    }
    m_manager->m_timers.erase(it);

    // 刷新
    m_next = GetCurrentMs() + m_ms;
    // 重新插入，因为刷新后定时器位置一定是在set中往后挪，所以不需要判断插入在set头部的情况
    // （插入在头部时需要通知调度器更新超时时间）
    m_manager->m_timers.insert(shared_from_this());
    return true;
}

// 重置定时器
bool Timer::reset(uint64_t ms, bool from_now){
    // 不需要reset的情况
    if(ms == m_ms && !from_now){
        return false;
    }
    if(!m_cb){
        // 没有回调函数，说明Timer已经被移除了
        return false;
    }
    // 删除
    auto it = m_manager->m_timers.find(shared_from_this());
    if(it == m_manager->m_timers.end()){
        return false;
    }
    m_manager->m_timers.erase(it);
    // 重置m_ms和m_next
    uint64_t start = 0;
    if(from_now){
        start = GetCurrentMs();
    } else {
        start = m_next - m_ms;
    }
    m_ms = ms;
    m_next = start + m_ms;
    // 重新插入，需要考虑插入到头部的情况
    m_manager->addTimer(shared_from_this());
    return true;
}

// 用于比较的仿函数
bool Timer::Comparator::operator()(const Timer::ptr& lhs, const Timer::ptr& rhs) const{
    if(!rhs){
        return false;
    }
    if(!lhs){
        return true;
    }
    // 比较下一次执行的时间
    if(lhs->m_next != rhs->m_next){
        return lhs->m_next < rhs->m_next;
    }
    // 无法比较时间时比较指针地址
    return lhs.get() < rhs.get();
}


// 构造函数
TimerManager::TimerManager(){
    // 初始化m_previousTime
    m_previousTime = GetCurrentMs();
}

// 需要让IOManager继承，所以声明为虚析构函数
TimerManager::~TimerManager(){  
}

// 添加计时器
Timer::ptr TimerManager::addTimer(uint64_t ms, std::function<void()> cb, 
                                  bool recurring){
    // 只进行构造Timer的工作，上锁插入操作交给重载版本完成
    Timer::ptr timer(new Timer(ms, cb, this, recurring));
    addTimer(timer);
    return timer;
}

static void OnTimer(std::weak_ptr<void> weak_cond, std::function<void()> cb){
    // weak_ptr在不增加智能指针引用的情况下判断条件是否还成立
    std::shared_ptr<void> tmp = weak_cond.lock();
    // 条件：weak_cond还未被释放（回调函数中还可进一步判断条件逻辑）
    if(tmp){
        cb();
    }
}

// 添加条件定时器
Timer::ptr TimerManager::addConditionTimer(uint64_t ms, std::function<void()> cb, 
                                std::weak_ptr<void> weak_cond, bool recurring){
    // 以std::bind(&OnTimer, weak_cond, cb)作为Timer的回调函数，回调时会进一步调用OnTimer判断条件是否成立
    return addTimer(ms, std::bind(&OnTimer, weak_cond, cb), recurring);
}

// 获取到最近一个定时器执行还剩多少时间
uint64_t TimerManager::getNextTimer(){
    RWMutexType::ReadLock lock(m_mutex);
    // 重置m_tickled
    m_tickled = false;
    // 如果没有设置timer，就返回一个最大值作为超时时间
    if(m_timers.empty()){
        return ~0ull;
    }

    const Timer::ptr& next = *m_timers.begin();
    uint64_t now_ms = GetCurrentMs();
    if(now_ms >= next->m_next){
        // 返回0表示已经超时
        return 0;
    } else {
        // 返回距离超时还剩余多少时间
        return next->m_next - now_ms;
    }
}

// 获取所有超时的定时器的回调函数，cbs为传出参数
void TimerManager::listExpireCb(std::vector<std::function<void()>>& cbs){
    uint64_t now_ms = GetCurrentMs();
    std::vector<Timer::ptr> expired;    // 存放超时的Timer

    RWMutexType::WriteLock lock(m_mutex);
    if(m_timers.empty()){
        return;
    }

    // it指向第一个没有超时的Timer，初始指向第一个Timer（超时时间最短）
    auto it = m_timers.begin();
    if(detectClockRollover(now_ms)){
        // 如果系统时间发生了回滚，则认为所有Timer都超时了
        it = m_timers.end();
    } else {
        if((*it)->m_next > now_ms){
            // 所有Timer都没有超时
            return;
        }
        Timer::ptr now_timer(new Timer(now_ms));
        it = m_timers.lower_bound(now_timer);
        // 处理刚好超时的情况（小概率）
        while(it != m_timers.end() && (*it)->m_next == now_ms){
            ++it;
        }
    }

    // 收集超时的Timer，并将这些Timer移出m_timers
    expired.insert(expired.begin(), m_timers.begin(), it);
    m_timers.erase(m_timers.begin(), it);

    // 收集超时Timer的回调函数
    cbs.reserve(expired.size());    // 优化：提前分配好vector的空间
    for(auto& timer : expired){
        cbs.push_back(timer->m_cb);
        if(timer->m_recurring){
            // 如果timer是循环定时器，则更新超时时间后重新加入set中
            timer->m_next = now_ms + timer->m_ms;
            m_timers.insert(timer);
        } else {
            // 如果不是循环计时器，则将cb置空，表示该定时器已经失效被移除
            timer->m_cb = nullptr;
        }
    }
    
}

// 返回当前是否有定时器
bool TimerManager::hasTimer(){
    RWMutexType::ReadLock lock(m_mutex);
    return !m_timers.empty();
}

// 重载的addTimer，负责上锁并将timer加入m_timers中
void TimerManager::addTimer(Timer::ptr timer){
    bool at_front = false;
    {
        // 上写锁
        RWMutexType::WriteLock lock(m_mutex);
        auto it = m_timers.insert(timer).first;
        at_front = (it == m_timers.begin()) && !m_tickled;
        if(at_front){
            // m_tickled的作用：防止频繁修改时不断触发onTimerInsertAtFront
            m_tickled = true;
        }
    }
    // 如果新的定时器插入到set首部（新定时器的超时时间最小），需要通知IO调度器重新设定超时时间
    if(at_front){
        onTimerInsertAtFront();
    }
}

// 检查服务器时间是否发生回滚
bool TimerManager::detectClockRollover(uint64_t now_ms){
    bool rollover = false;
    // 当前时间比上一次执行时间早1h，则认为发生了回滚
    if(now_ms < m_previousTime - 1000*60*60){
        rollover = true;
    }
    m_previousTime = now_ms;
    return rollover;
}



}