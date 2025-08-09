#include "fd_manager.h"
#include "hook.h"
#include <sys/stat.h>


namespace sylar{

FdCtx::FdCtx(int fd)
    : m_isInit(false)
    , m_isSocket(false)
    , m_sysNonblock(false)
    , m_usrNonblock(false)
    , m_isClosed(false)
    , m_fd(fd)
    , m_recvTimeout(-1)
    , m_sendTimeout(-1){
    init();
}

FdCtx::~FdCtx(){
}


// 设置超时时间
// type: SO_RCVTIMEO(读超时), SO_SNDTIMEO(写超时)
void FdCtx::setTimeout(int type, uint64_t v){
    if(type == SO_RCVTIMEO){
        m_recvTimeout = v;
    } else {
        m_sendTimeout = v;
    }
}

// 获取超时时间
uint64_t FdCtx::getTimeout(int type){
    if(type == SO_RCVTIMEO){
        return m_recvTimeout;
    } else if(type == SO_SNDTIMEO) {
        return m_sendTimeout;
    } else {
        return -1;
    }
}


bool FdCtx::init(){
    if(m_isInit){
        return true;
    }

    // 使用stat判断文件描述符是否是socket
    struct stat fd_stat;
    if(fstat(m_fd, &fd_stat) != -1){
        // fstat调用成功（失败时按初始值，两者都为false）
        m_isInit = true;
        m_isSocket = S_ISSOCK(fd_stat.st_mode);
    }

    // 如果fd为socket，则sysNonblock需要设置为非阻塞(适配epoll ET)，否则保持初始值false即可
    if(m_isSocket){
        // 获取fd状态
        int flags = fcntl_f(m_fd, F_GETFL, 0);
        // 设置fd为非阻塞
        if(!(flags & O_NONBLOCK)){
            fcntl_f(m_fd, F_SETFL, flags | O_NONBLOCK);
        }
        m_sysNonblock = true;
    }

    return m_isInit;
}


FdManager::FdManager(){
    m_fds.resize(64);
}

// 获取/创建文件描述符上下文FdCtx
// auto_create：如果不存在FdCtx则自动创建
FdCtx::ptr FdManager::get(int fd, bool auto_create){
    if(fd == -1){
        return nullptr;
    }

    RWMutexType::ReadLock lockR(m_mutex);
    if(fd >= (int)m_fds.size()){
        if(!auto_create){
            // fd越界且没有创建需求，返回nullptr
            return nullptr;
        }
        // fd越界且有创建需求，需要扩充容器大小
        m_fds.resize(fd * 1.5);
    } else {
        if(m_fds[fd] || !auto_create){
            // fd存在，或fd不存在但没有创建需求
            return m_fds[fd];
        }
    }
    lockR.unlock();

    // 有自动创建的需求
    RWMutexType::WriteLock lockW(m_mutex);
    FdCtx::ptr ctx(new FdCtx(fd));
    m_fds[fd] = ctx;
    return ctx;
}

// 删除FdCtx
void FdManager::del(int fd){
    RWMutexType::WriteLock lockW(m_mutex);
    if((int)m_fds.size() <= fd){
        return;
    }
    // 不使用erase，而是重置fd实现复用
    m_fds[fd].reset();
}




}