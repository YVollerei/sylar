#pragma once

#include "noncopyable.h"
#include <pthread.h>
#include <semaphore.h>
#include <stdint.h>
#include <atomic>



namespace sylar{


// RAII类封装信号量
class Semaphore: public Noncopyable{
public:
    explicit Semaphore(uint32_t count = 0);

    ~Semaphore();

    // 信号量P操作：获取/等待信号量
    void wait();

    // 信号量V操作：释放信号量
    void notify();

private:
    // 信号量变量
    sem_t m_semaphore;
};


// RAII类封装局部锁
// 接收一个锁，构造时自动加锁，析构时自动解锁
// 功能类似 std::lock_guard，但支持手动上锁/解锁
template<typename T>
struct ScopedLockImpl{
public:
    ScopedLockImpl(T& mutex)
        : m_mutex(mutex)
        , m_locked(false){
        lock();
    }

    ~ScopedLockImpl(){
        unlock();
    }

    // 上锁操作
    void lock(){
        if(!m_locked){
            m_mutex.lock();
            m_locked = true;
        }
    }

    // 解锁操作
    void unlock(){
        if(m_locked){
            m_mutex.unlock();
            m_locked = false;
        }
    }

private:
    T& m_mutex;
    // 当前锁的状态
    bool m_locked;
};


// RAII类封装局部写锁
template<typename T>
struct ReadScopedLockImpl{
public:
    ReadScopedLockImpl(T& mutex)
        : m_mutex(mutex)
        , m_locked(false){
        lock();
    }

    ~ReadScopedLockImpl(){
        unlock();
    }

    // 上锁操作
    void lock(){
        if(!m_locked){
            m_mutex.rdlock();
            m_locked = true;
        }
    }

    // 解锁操作
    void unlock(){
        if(m_locked){
            m_mutex.unlock();
            m_locked = false;
        }
    }

private:
    T& m_mutex;
    // 使用atomic变量来保证m_locked的多线程安全性
    std::atomic<bool> m_locked;
};


// RAII类封装范围锁
// 接收一个锁，构造时自动加锁，析构时自动解锁
template<typename T>
struct WriteScopedLockImpl{
public:
    WriteScopedLockImpl(T& mutex)
        : m_mutex(mutex)
        , m_locked(false){
        lock();
    }

    ~WriteScopedLockImpl(){
        unlock();
    }

    // 上锁操作
    void lock(){
        if(!m_locked){
            m_mutex.wrlock();
            m_locked = true;
        }
    }

    // 解锁操作
    void unlock(){
        if(m_locked){
            m_mutex.unlock();
            m_locked = false;
        }
    }

private:
    T& m_mutex;
    // 使用atomic变量来保证m_locked的多线程安全性
    std::atomic<bool> m_locked;
};


// RAII类封装读写锁
// 读写锁可实现高并发读，支持多个线程同时读取，适合读多写少的场景
class RWMutex: public Noncopyable{
public:
    using ReadLock = ReadScopedLockImpl<RWMutex>;
    using WriteLock = WriteScopedLockImpl<RWMutex>;

    RWMutex(){
        pthread_rwlock_init(&m_mutex, nullptr);
    }

    ~RWMutex(){
        pthread_rwlock_destroy(&m_mutex);
    }

    void rdlock(){
        pthread_rwlock_rdlock(&m_mutex);
    }

    void wrlock(){
        pthread_rwlock_wrlock(&m_mutex);
    }

    void unlock(){
        pthread_rwlock_unlock(&m_mutex);
    }

private:
    pthread_rwlock_t m_mutex;
};


// RAII封装互斥量
// 互斥量更简单高效，适合读写均衡或写多读少的场景
class Mutex{
public:
    using Lock = ScopedLockImpl<Mutex>;

    Mutex(){
        pthread_mutex_init(&m_mutex, 0);
    }

    ~Mutex(){
        pthread_mutex_destroy(&m_mutex);
    }

    void lock(){
        pthread_mutex_lock(&m_mutex);
    }

    void unlock(){
        pthread_mutex_unlock(&m_mutex);
    }

private:
    pthread_mutex_t m_mutex;
};


// RAII类封装自旋锁
// 自旋锁使锁被占用时，线程进入忙等状态，所以自旋锁适合短时间持有锁的场景
class SpinLock{
public:
    using Lock = ScopedLockImpl<SpinLock>;

    SpinLock(){
        pthread_spin_init(&m_mutex, 0);
    }

    ~SpinLock(){
        pthread_spin_destroy(&m_mutex);
    }

    void lock(){
        pthread_spin_lock(&m_mutex);
    }

    void unlock(){
        pthread_spin_unlock(&m_mutex);
    }

private:
    pthread_spinlock_t m_mutex;
};


// 空读写锁，测试用
class NullRWMutex: public Noncopyable{
public:
    using ReadLock = ReadScopedLockImpl<NullRWMutex>;
    using WriteLock = WriteScopedLockImpl<NullRWMutex>;

    NullRWMutex(){}
    ~NullRWMutex(){}
    void rdlock(){}
    void wrlock(){}
    void unlock(){}
};


// 空互斥量，测试用
class NullMutex{
public:
    using Lock = ScopedLockImpl<NullMutex>;

    NullMutex(){}
    ~NullMutex(){}
    void lock(){}
    void unlock(){}
};


}