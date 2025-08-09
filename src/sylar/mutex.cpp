#include "mutex.h"
#include "log.h"
#include <stdexcept>

namespace sylar{

static Logger::ptr g_logger = SYLAR_LOG_ROOT();


Semaphore::Semaphore(uint32_t count){
    if(sem_init(&m_semaphore, 0, count)){
        SYLAR_LOG_ERROR(g_logger) << "sem_init error";
        throw std::logic_error("sem_init error");
    }
}

Semaphore::~Semaphore(){
    sem_destroy(&m_semaphore);
}

void Semaphore::wait(){
    // sem_t不需要注意虚假唤醒问题
    if(sem_wait(&m_semaphore)){
        SYLAR_LOG_ERROR(g_logger) << "sem_wait error";
        throw std::logic_error("sem_wait error");
    }
}

void Semaphore::notify(){
    if(sem_post(&m_semaphore)){
        SYLAR_LOG_ERROR(g_logger) << "sem_post error";
        throw std::logic_error("sem_post error");
    }
}


}