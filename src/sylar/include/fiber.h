#pragma once

/**
 * @file fiber.h
 * @brief 协程类定义
 * @details 实现了一个基于ucontext的协程类，支持协程的创建、切换、让出等基本操作
 */

#include <ucontext.h>
#include <memory>
#include <functional>


namespace sylar{

/**
 * @class Fiber
 * @brief 协程类
 * @details 继承自 enable_shared_from_this 以支持智能指针管理
 */
class Fiber: public std::enable_shared_from_this<Fiber>{
public:
    /// @brief 协程智能指针类型定义
    using ptr = std::shared_ptr<Fiber>;

    /**
     * @brief 协程状态枚举
     * @details 协程状态枚举，简化为执行中、结束、就绪三种状态
     */
    enum State {
        RUNNING,    ///< 执行中状态
        TERM,       ///< 执行完成状态（结束状态）
        READY,      ///< 就绪状态（可执行状态）
    };


private:
    /**
     * @brief 私有的默认构造函数
     * @details 只能由GetThis()调用，用于构造线程的第一个协程（主协程）
     */
    Fiber();

public:
    /**
     * @brief 创建子协程的构造函数
     * @param[in] cb 协程执行的函数
     * @param[in] run_in_scheduler 是否参与调度器调度，默认为true
     * @param[in] stacksize 协程栈大小，默认为0
     */
    Fiber(std::function<void()> cb, bool run_in_scheduler = true, size_t stacksize = 0);

    /**
     * @brief 析构函数
     * @details 释放协程栈空间
     */
    ~Fiber();

    /**
     * @brief 重置协程状态和入口函数
     * @param[in] cb 新的协程执行函数
     * @details 复用已经分配的协程栈空间
     */
    void reset(std::function<void()> cb);

    /**
     * @brief 将当前协程切换为运行状态
     */
    void resume();

    /**
     * @brief 将当前协程切换至后台
     */
    void yield();

    /**
     * @brief 获取协程ID
     * @return 返回协程ID
     */
    uint64_t getId() const { return m_id; }

    /**
     * @brief 获取协程状态
     * @return 返回当前协程状态
     */
    State getState() const { return m_state; }

    /**
     * @brief 获取当前正在执行的协程
     * @return 返回当前协程的智能指针
     * @details 可用于初始化主协程
     */
    static Fiber::ptr GetThis();

    /**
     * @brief 设置当前正在执行的协程
     * @param[in] f 要设置的协程指针
     */
    static void SetThis(Fiber* f);

    /**
     * @brief 获取当前协程ID
     * @return 返回当前协程ID
     */
    static uint64_t GetFiberId();

    /**
     * @brief 获取当前系统中的协程总数
     * @return 返回协程总数
     */
    static uint64_t TotalFibers();

    /**
     * @brief 协程执行函数
     * @details 作为协程统一的入口函数
     */
    static void MainFunc();

    /**
     * @brief 让出当前正在运行的协程
     */
    static void YieldFiber();

private:
    uint64_t m_id = 0;           ///< 协程id（主协程id为0）
    uint32_t m_stacksize = 0;    ///< 协程运行栈大小
    State m_state = READY;       ///< 协程状态
    ucontext_t m_ctx;            ///< 协程上下文
    void* m_stack = nullptr;     ///< 协程运行栈指针
    std::function<void()> m_cb;  ///< 协程运行函数
    bool m_runInScheduler;       ///< 是否参与调度器调度
};

}