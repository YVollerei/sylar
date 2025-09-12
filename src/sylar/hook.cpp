#include "hook.h"
#include "log.h"
#include "config.h"
#include "fiber.h"
#include "iomanager.h"
#include "fd_manager.h"
#include <dlfcn.h>


static sylar::Logger::ptr g_logger = SYLAR_LOG_NAME("system");

// connect超时时间的配置项，默认5s
static sylar::ConfigVar<int>::ptr g_tcp_connect_timeout = 
    sylar::Config::Lookup("tcp.connect.timeout", 5000, "tcp connect timeout");

// 使用宏简化hook声明
#define HOOK_FUN(XX) \
    XX(sleep) \
    XX(usleep) \
    XX(nanosleep) \
    XX(socket) \
    XX(connect) \
    XX(accept) \
    XX(read) \
    XX(readv) \
    XX(recv) \
    XX(recvfrom) \
    XX(recvmsg) \
    XX(write) \
    XX(writev) \
    XX(send) \
    XX(sendto) \
    XX(sendmsg) \
    XX(close) \
    XX(fcntl) \
    XX(ioctl) \
    XX(setsockopt)



namespace sylar{

// 线程局部量，表示本线程是否启用hook
static thread_local bool t_hook_enable = false;

// 当前线程是否启用hook
bool is_hook_enable(){
    return t_hook_enable;
}

// 设置当前线程的hook状态
void set_hook_enable(bool flag){
    t_hook_enable = flag;
}

// 初始化hook
void hook_init(){
    static bool is_inited = false;
    if(is_inited){
        return;
    }

// 以下宏定义的例子：XX(sleep) 展开为： sleep_f = (sleep_fun)dlsym(RTLD_NEXT, "sleep");
// dlsym(RTLD_NEXT, sleep") 查找动态库中原始的 sleep 函数地址（绕过 Hook 的版本）
// 这样 sleep_f 就获取到了非hook版本的原始 sleep 实现
#define XX(name) name ## _f = (name ## _fun)dlsym(RTLD_NEXT, #name);
    HOOK_FUN(XX);
#undef XX
}

// connect超时时间
static uint64_t s_connect_timeout = -1;

// 全局静态变量的构造发生在main函数之前，利用这一特性初始化hook
struct _HookIniter
{
    _HookIniter(){
        // 初始化hook
        hook_init();

        // 使用配置项初始化connect超时时间
        s_connect_timeout = g_tcp_connect_timeout->getValue();
        // 添加回调
        g_tcp_connect_timeout->addListener([](const int& oldVal, const int& newVal){
            SYLAR_LOG_INFO(g_logger) << "g_tcp_connect_timeout: " << oldVal << " to " << newVal;
            // 回调函数中更新s_connect_timeout
            s_connect_timeout = newVal;
        });
    }
};
static _HookIniter s_hook_initer;

}


// 辅助条件定时器的结构体，成员cancelled表示定时器是否被取消
struct timer_info{
    int cancelled = 0;
};


// fd：文件描述符
// fun：hook前的原函数
// hook_fun_name：被hook的函数名称
// event：IO事件类型（IOManager::Event）
// timeout_so：超时类型（SO_RCVTIMEO(读超时), SO_SNDTIMEO(写超时)）
// args...：fun函数签名中除fd外的其他参数
template<typename OriginFun, typename... Args>
static ssize_t do_io(int fd, OriginFun fun, const char* hook_fun_name,
        uint32_t event, int timeout_so, Args&&... args){
    if(!sylar::t_hook_enable){
        return fun(fd, std::forward<Args>(args)...);
    }

    // 获取fd上下文
    sylar::FdCtx::ptr ctx = sylar::FdMgr::GetInstance()->get(fd);
    if(!ctx){
        // 如果ctx不存在，就假设它不是socket，使用原版的系统调用
        return fun(fd, std::forward<Args>(args)...);
    }

    if(ctx->isClose()){
        // 如果ctx已经关闭，则返回错误
        errno = EBADF;
        return -1;
    }

    if(!ctx->isSocket() || ctx->getUserNonblock()){
        // 不是socket或用户设置了非阻塞，则使用原版系统调用
        return fun(fd, std::forward<Args>(args)...);
    }

    /// -----以下为hook部分-----

    // 获取超时时间
    uint64_t to = ctx->getTimeout(timeout_so);
    // 因为需要使用condition timer，所以需要一个timer_info结构体来存放条件
    std::shared_ptr<timer_info> tinfo(new timer_info);

    // 尝试对socket进行IO操作
    // 处理 EAGAIN 错误：
    //  1.添加一个事件监听等待资源变为可用
    //  2.如果有设置超时时间，则还需要添加一个定时器，如果超时了就取消该事件监听
    // (EAGAIN表示资源暂时不可用，如无数据可读/写缓冲区已满，需要等待资源变为可用)
    ssize_t n;
    while(true){
        // EINTR表示系统中断，如果被中断则重新尝试操作
        do{
            n = fun(fd, std::forward<Args>(args)...);
        }while(n == -1 && errno == EINTR);

        // 重点处理EAGAIN
        if(n == -1 && errno == EAGAIN){
            sylar::IOManager* iom = sylar::IOManager::GetThis();
            sylar::Timer::ptr timer;
            std::weak_ptr<timer_info> winfo(tinfo);

            // 如果设置了超时事件，就添加一个定时器事件
            if(to != (uint64_t)-1){
                // 创建条件定时器
                timer = iom->addConditionTimer(to, [winfo, fd, iom, event](){
                    // 以下是定时器回调函数，在定时器超时后触发，执行的工作是取消事件监听
                    auto t = winfo.lock();
                    if(!t || t->cancelled){
                        // 如果监听期间timer_info被释放，或定时器被取消了，则直接返回
                        return;
                    }
                    // 设置定时器状态为超时
                    t->cancelled = ETIMEDOUT;
                    // 取消事件监听（取消前还会强制唤醒触发一次）
                    iom->cancelEvent(fd, (sylar::IOManager::Event)(event));
                }, winfo);
            }

            // 添加事件监听
            // addEvent参数中的回调函数为空，表示将本协程作为回调，IO事件触发后会resume到现在这个协程
            int rt = iom->addEvent(fd, (sylar::IOManager::Event)(event));
            if(rt){
                // addEvent调用失败，记录错误日志，并取消定时器，防止误触发
                SYLAR_LOG_ERROR(g_logger) << hook_fun_name << ": addEvent("
                        << fd << ", " << event <<")";
                if(timer){
                    timer->cancel();
                }
                return -1;
            } else {
                // 注册事件成功，本协程yield让出执行权，等待注册的IO事件发生后再resume
                sylar::Fiber::GetThis()->yield();
                
                // 注册的I/O事件触发或定时器超时，resume回到这里
                if(timer){
                    // 同上，取消定时器防止误触发
                    timer->cancel();
                }

                // resume的原因是定时器超时，则返回-1表示操作失败
                if(tinfo->cancelled == ETIMEDOUT){
                    errno = tinfo->cancelled;
                    return -1;
                }

                // 否则说明resume的原因是I/O事件已就绪，返回while开始处重新尝试调用fun（使用while替代goto）
                continue;
            }
        }
        // 正常情况不需要retry
        break;
    }
    return n;
}


extern "C"{

// 初始化函数指针对象
// sleep_fun sleep_f = nullptr;
#define XX(name) name ## _fun name ## _f = nullptr;
    HOOK_FUN(XX)
#undef XX

// sleep
unsigned int sleep(unsigned int seconds){
    if(!sylar::is_hook_enable()){
        return sleep_f(seconds);
    }

    sylar::Fiber::ptr fiber = sylar::Fiber::GetThis();
    sylar::IOManager* iom = sylar::IOManager::GetThis();
    // 以定时器方式实现异步sleep
    iom->addTimer(seconds * 1000, [fiber, iom](){
        iom->schedule(fiber, -1);
    });
    // 让出执行权，在后台等待sleep定时结束（实现异步sleep）
    fiber->yield();
    // sleep定时结束后从此处resume（回到调用sleep的协程）
    return 0;
}

int usleep(useconds_t usec){
    // 整体实现同sleep
    if(!sylar::is_hook_enable()){
        return usleep_f(usec);
    }

    sylar::Fiber::ptr fiber = sylar::Fiber::GetThis();
    sylar::IOManager* iom = sylar::IOManager::GetThis();
    // 定时器只支持到毫秒级
    iom->addTimer(usec / 1000, [fiber, iom](){
        iom->schedule(fiber, -1);
    });
    fiber->yield();
    return 0;
}

int nanosleep(const struct timespec *req, struct timespec *rem){
    if(!sylar::is_hook_enable()){
        return nanosleep_f(req, rem);
    }
    // 计算毫秒级的时间
    int time_ms = req->tv_sec * 1000 + req->tv_nsec / 1000 / 1000;
    // 和上面两个sleep函数相同
    sylar::Fiber::ptr fiber = sylar::Fiber::GetThis();
    sylar::IOManager* iom = sylar::IOManager::GetThis();
    iom->addTimer(time_ms, [fiber, iom](){
        iom->schedule(fiber, -1);
    });
    fiber->yield();
    return 0;
}

// socket
int socket(int domain, int type, int protocol){
    if(!sylar::is_hook_enable()){
        return socket_f(domain, type, protocol);
    }

    int fd = socket_f(domain, type, protocol);
    // 使用FdManager管理获取的socket fd
    if(fd >= 0){
        sylar::FdMgr::GetInstance()->get(fd, true);
    }
    return fd;
}

// connect_with_timeout用于在连接超时的情况下处理非阻塞socket连接的实现，它的实现与do_io有点类似
int connect_with_timeout(int sockfd, const struct sockaddr *addr, socklen_t addrlen, uint64_t timeout_ms){
    if(!sylar::is_hook_enable()){
        return connect_f(sockfd, addr, addrlen);
    }
    sylar::FdCtx::ptr ctx = sylar::FdMgr::GetInstance()->get(sockfd);
    if(!ctx || ctx->isClose()){
        errno = EBADF;
        return -1;
    }

    // 不是socket时使用原版调用
    if(!ctx->isSocket()){
        return connect_f(sockfd, addr, addrlen);
    }
    // 用户设置nonblock时使用原版调用
    if(ctx->getUserNonblock()){
        return connect_f(sockfd, addr, addrlen);
    }

    // SYLAR_LOG_DEBUG(g_logger) << "try connect";
    // 尝试connect操作
    int n = connect_f(sockfd, addr, addrlen);
    if(n == 0){
        return 0;
    } else if(n != -1 || errno != EINPROGRESS){
        // 发生错误且连接请求不处于等待状态，直接返回
        return n;
    }

    // SYLAR_LOG_DEBUG(g_logger) << "connect errno = EINPROGRESS";
    // 处理EINPROGRESS错误，处理逻辑与do_io处理EAGAIN类似，注册一个事件监听+定时器
    // EINPROGRESS 通常表明某个操作无法立即完成，但已经开始执行，需要进一步等待操作完成。
    sylar::IOManager* iom = sylar::IOManager::GetThis();
    sylar::Timer::ptr timer;
    std::shared_ptr<timer_info> tinfo(new timer_info);
    std::weak_ptr<timer_info> winfo(tinfo);

    // 添加定时器
    if(timeout_ms != (uint64_t)-1){
        timer = iom->addConditionTimer(timeout_ms, [winfo, sockfd, iom](){
            auto t = winfo.lock();
            if(!t || t->cancelled){
                return;
            }
            t->cancelled = ETIMEDOUT;
            iom->cancelEvent(sockfd, sylar::IOManager::WRITE);
        }, winfo);
    }
    SYLAR_LOG_DEBUG(g_logger) << "Timer added, timeout=" << timeout_ms;

    // I/O事件监听，监听socket上的可写事件
    int rt = iom->addEvent(sockfd, sylar::IOManager::WRITE);
    SYLAR_LOG_DEBUG(g_logger) << "Event added, rt=" << rt;
    if(rt == 0){
        SYLAR_LOG_DEBUG(g_logger) << "Connect yield";
        sylar::Fiber::GetThis()->yield();
        SYLAR_LOG_DEBUG(g_logger) << "Connect resume";
        // resume
        if(timer){
            timer->cancel();
        }
        if(tinfo->cancelled == ETIMEDOUT){
            errno = tinfo->cancelled;
            return -1;
        }
    } else {
        SYLAR_LOG_ERROR(g_logger) << "connect addEvent(" << sockfd << ", WRITE)";
        if(timer){
            timer->cancel();
        }
        return -1;
    }

    // 最后检查connect socket是否成功建立
    int error = 0;
    socklen_t len = sizeof(int);
    if(getsockopt(sockfd, SOL_SOCKET, SO_ERROR, &error, &len) == -1){
        return -1;
    }
    if(!error){
        return 0;
    } else {
        errno = error;
        return -1;
    }
}

int connect(int sockfd, const struct sockaddr *addr, socklen_t addrlen){
    // 默认为connect添加一个超时时间
    return connect_with_timeout(sockfd, addr, addrlen, sylar::s_connect_timeout);
}

int accept(int sockfd, struct sockaddr *addr, socklen_t *addrlen){
    // 监听socket上的连接请求通常会被视为可读事件
    int fd = do_io(sockfd, accept_f, "accept", sylar::IOManager::READ, SO_RCVTIMEO, addr, addrlen);
    // 使用FdManager管理获取的socket fd
    if(fd >= 0){
        sylar::FdMgr::GetInstance()->get(fd, true);
    }
    return fd;
}

// read
ssize_t read(int fd, void *buf, size_t count){
    return do_io(fd, read_f, "read", sylar::IOManager::READ, SO_RCVTIMEO, buf, count);
}

ssize_t readv(int fd, const struct iovec *iov, int iovcnt){
    return do_io(fd, readv_f, "readv", sylar::IOManager::READ, SO_RCVTIMEO, iov, iovcnt);
}

ssize_t recv(int sockfd, void *buf, size_t len, int flags){
    return do_io(sockfd, recv_f, "recv", sylar::IOManager::READ, SO_RCVTIMEO, buf, len, flags);
}

ssize_t recvfrom(int sockfd, void *buf, size_t len, int flags, struct sockaddr *src_addr, socklen_t *addrlen){
    return do_io(sockfd, recvfrom_f, "recvfrom", sylar::IOManager::READ, SO_RCVTIMEO, buf, len, flags, src_addr, addrlen);
}

ssize_t recvmsg(int sockfd, struct msghdr *msg, int flags){
    return do_io(sockfd, recvmsg_f, "recvmsg", sylar::IOManager::READ, SO_RCVTIMEO, msg, flags);
}

// write
ssize_t write(int fd, const void *buf, size_t count){
    return do_io(fd, write_f, "write", sylar::IOManager::WRITE, SO_SNDTIMEO, buf, count);
}

ssize_t writev(int fd, const struct iovec *iov, int iovcnt){
    return do_io(fd, writev_f, "writev", sylar::IOManager::WRITE, SO_SNDTIMEO, iov, iovcnt);
}

ssize_t send(int sockfd, const void *buf, size_t len, int flags){
    return do_io(sockfd, send_f, "send", sylar::IOManager::WRITE, SO_SNDTIMEO, buf, len, flags);
}

ssize_t sendto(int sockfd, const void *buf, size_t len, int flags, const struct sockaddr *dest_addr, socklen_t addrlen){
    return do_io(sockfd, sendto_f, "sendto", sylar::IOManager::WRITE, SO_SNDTIMEO, buf, len, flags, dest_addr, addrlen);
}

ssize_t sendmsg(int sockfd, const struct msghdr *msg, int flags){
    return do_io(sockfd, sendmsg_f, "sendmsg", sylar::IOManager::WRITE, SO_SNDTIMEO, msg, flags);
}


int close(int fd){
    if(!sylar::is_hook_enable()){
        return close_f(fd);
    }
    // 关闭前需要处理Fd上下文
    sylar::FdCtx::ptr ctx = sylar::FdMgr::GetInstance()->get(fd);
    if(ctx){
        // 取消fd上注册的所有IO事件
        auto iom = sylar::IOManager::GetThis();
        if(iom){
            iom->cancelAll(fd);
        }
        // 从FdManager中删除该fd
        sylar::FdMgr::GetInstance()->del(fd);
    }
    return close_f(fd);
}


// socketop
int fcntl(int fd, int cmd, ... /* arg */ ){
    // 主要处理cmd为F_SETFL和F_GETFL的情况，其余按参数分组处理（解析可变参数后调用原版系统调用）
    va_list va;
    va_start(va, cmd);
    switch(cmd){
        case F_SETFL:
            {
                // 提取可变参数
                int arg = va_arg(va, int);
                va_end(va);

                sylar::FdCtx::ptr ctx = sylar::FdMgr::GetInstance()->get(fd);
                if(!ctx || ctx->isClose() || !ctx->isSocket()){
                    return fcntl_f(fd, cmd, arg);
                }
                // 根据arg值设置用户nonblock
                ctx->setUserNonblock(arg & O_NONBLOCK);
                // 实际是否设置阻塞由系统nonblock决定
                if(ctx->getSysNonblock()){
                    arg |= O_NONBLOCK;
                } else {
                    arg &= ~O_NONBLOCK;
                }
                return fcntl_f(fd, cmd, arg);
            }
            break;

        case F_GETFL:
            {
                va_end(va);
                int arg = fcntl_f(fd, cmd);
                sylar::FdCtx::ptr ctx = sylar::FdMgr::GetInstance()->get(fd);
                if(!ctx || ctx->isClose() || !ctx->isSocket()){
                    return arg;
                }

                // 这里返回的是用户nonblock
                if(ctx->getUserNonblock()){
                    return arg | O_NONBLOCK;
                } else {
                    return arg & ~O_NONBLOCK;
                }
            }
            break;

    // 其余类型1：输入参数为int
        case F_DUPFD:
        case F_DUPFD_CLOEXEC:
        case F_SETFD:
        case F_SETOWN:
        case F_SETSIG:
        case F_SETLEASE:
        case F_NOTIFY:
#ifdef F_SETPIPE_SZ
        case F_SETPIPE_SZ:
#endif
        {
            int arg = va_arg(va, int);
            va_end(va);
            return fcntl_f(fd, cmd, arg);
        }
        break;

    // 其余类型2：输入参数为void
        case F_GETFD:
        case F_GETOWN:
        case F_GETSIG:
        case F_GETLEASE:
#ifdef F_GETPIPE_SZ
        case F_GETPIPE_SZ:
#endif
        {
            va_end(va);
            return fcntl_f(fd, cmd);
        }
        break;

    // 其余类型3：输入参数为flock*
        case F_SETLK:
        case F_SETLKW:
        case F_GETLK:
        case F_OFD_GETLK:
        case F_OFD_SETLK:
        case F_OFD_SETLKW:
        {
            struct flock* arg = va_arg(va, struct flock*);
            va_end(va);
            return fcntl_f(fd, cmd, arg);
        }
        break;

    // 其余类型4：输入参数为f_owner_ex*
        case F_GETOWN_EX:
        case F_SETOWN_EX:
        {
            struct f_owner_ex* arg = va_arg(va, struct f_owner_ex*);
            va_end(va);
            return fcntl_f(fd, cmd, arg);
        }
        break;
    // 默认
        default:
        {
            va_end(va);
            return fcntl_f(fd, cmd);
        }
    }
}

int ioctl(int fd, unsigned long request, ...){
    va_list va;
    va_start(va, request);
    void* arg = va_arg(va, void*);
    va_end(va);

    // request==FIONBIO时，ioctl的功能为控制文件描述符的非阻塞模式
    // 此时arg==0表示阻塞模式，arg==1表示非阻塞模式
    if(request == FIONBIO){
        bool usrNonblock = !!(int*)arg;
        sylar::FdCtx::ptr ctx = sylar::FdMgr::GetInstance()->get(fd);
        if(!ctx || ctx->isClose() || !ctx->isSocket()){
            return ioctl_f(fd, request, arg);
        }
        // 根据arg参数设置用户nonblock
        ctx->setUserNonblock(usrNonblock);
    }
    return ioctl_f(fd, request, arg);
}

int setsockopt(int sockfd, int level, int optname, const void *optval, socklen_t optlen){
    if(!sylar::is_hook_enable()){
        return setsockopt_f(sockfd, level, optname, optval, optlen);
    }

    // 设置的socket超时时间需要额外记录
    if(level == SOL_SOCKET){
        if(optname == SO_RCVTIMEO || optname == SO_SNDTIMEO){
            sylar::FdCtx::ptr ctx = sylar::FdMgr::GetInstance()->get(sockfd);
            if(ctx){
                const timeval* v = (const timeval*)optval;
                // 根据参数设置fd上下文的超时时间
                ctx->setTimeout(optname, v->tv_sec * 1000 + v->tv_usec / 1000);
            }
        }
    }
    // 记录完超时时间，调用原版函数
    return setsockopt_f(sockfd, level, optname, optval, optlen);
}



}