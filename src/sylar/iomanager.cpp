#include <cstring>
#include <unistd.h>
#include <fcntl.h>
#include "iomanager.h"
#include "log.h"
#include "macro.h"


static sylar::Logger::ptr g_logger = SYLAR_LOG_NAME("system");



namespace sylar{

// 构造函数
IOManager::IOManager(size_t thread, bool use_caller, const std::string& name)
    :Scheduler(thread, use_caller, name){
    // 创建epoll
    m_epfd = epoll_create(42);
    SYLAR_ASSERT(m_epfd > 0);
    
    // 创建pipe，管道用于实现tickle机制（tickle写入写端，epoll_wait监听读端）
    int rt = pipe(m_pipefds);
    SYLAR_ASSERT(!rt);

    // 创建监听管道读端的epoll事件
    epoll_event event;
    memset(&event, 0, sizeof(epoll_event));     // 初始化：置空event
    event.events = EPOLLIN | EPOLLET;           // 设置边缘触发模式（ET）
    event.data.fd = m_pipefds[0];
    
    // 设置管道读端的fd为非阻塞式（O_NONBLOCK），因为ET模式要求fd必须非阻塞
    rt = fcntl(m_pipefds[0], F_SETFL, O_NONBLOCK);
    SYLAR_ASSERT(!rt)

    // 将事件加入epoll监听
    rt = epoll_ctl(m_epfd, EPOLL_CTL_ADD, m_pipefds[0], &event);
    SYLAR_ASSERT(!rt);

    // 初始化容器大小
    contextResize(32);
    
    // 启动调度线程池
    start();
}

// 析构函数
IOManager::~IOManager(){
    // 停止调度线程池
    stop();
    // 关闭所有socket
    close(m_epfd);
    close(m_pipefds[0]);
    close(m_pipefds[1]);
    // 销毁FdContext
    for(auto& i : m_fdContexts){
        if(i){
            delete i;
        }
    }
}

// 重新设置m_fdContext数组的大小
void IOManager::contextResize(size_t size){
    m_fdContexts.resize(size);

    for(size_t i = 0; i < size; ++i){
        if(!m_fdContexts[i]){
            // 初始化扩充部分的FdContext，以容器索引作为fd
            m_fdContexts[i] = new FdContext;
            m_fdContexts[i]->fd = i;
        }
    }
}

// 添加事件（接受fd三元组）
int IOManager::addEvent(int fd, Event event, std::function<void()> cb){
    FdContext* fd_ctx = nullptr;
    // 先上读锁
    RWMutexType::ReadLock lockR(m_mutex);
    // 找到指定的fd，如果fd不存在，就重新分配一个
    if((int)m_fdContexts.size() > fd){
        fd_ctx = m_fdContexts[fd];
        lockR.unlock();
    } else {
        // 改为加写锁，重新分配空间
        lockR.unlock();
        RWMutexType::WriteLock lockW(m_mutex);
        // 新分配时分配一定的预留空间，以减少触发锁的次数（空间换时间）
        contextResize(fd * 1.5);
        fd_ctx = m_fdContexts[fd];
    }

    // 设置epoll，将event注册到epoll的事件监听中
    FdContext::MutexType::Lock lock(fd_ctx->mutex);
    // 同一个fd不允许注册相同事件
    if(fd_ctx->events & event){
        SYLAR_LOG_ERROR(g_logger) << "addEvent assert fd=" << fd
                                  << " event=" << (EPOLL_EVENTS)event
                                  << " fd_ctx.event=" << (EPOLL_EVENTS)fd_ctx->events;
        SYLAR_ASSERT(!(fd_ctx->events & event));
    }
    // 将新事件注册到epoll中，使用epoll_event的私有指针存储FdContext的位置
    int op = fd_ctx->events ? EPOLL_CTL_MOD : EPOLL_CTL_ADD;
    epoll_event epevent;
    epevent.events = EPOLLET | fd_ctx->events | event;
    epevent.data.ptr = fd_ctx;

    int rt = epoll_ctl(m_epfd, op, fd, &epevent);
    if(rt){
        SYLAR_LOG_ERROR(g_logger) << "epoll_ctl(" << m_epfd << ", "
                                  << op << ", " << fd << ", " << (EPOLL_EVENTS)epevent.events << "):"
                                  << rt << " (" << errno << ") (" << strerror(errno) << ") fd_ctx->events="
                                  << (EPOLL_EVENTS)fd_ctx->events;
        return -1;
    }

    // 待执行的IO事件数+1
    ++m_pendingEventCount;

    // 设置FdContext
    fd_ctx->events = (Event)(fd_ctx->events | event);
    FdContext::EventContext& event_ctx = fd_ctx->getEventContext(event);
    // 确保EventContext中没有其他正在执行的调度器、函数或协程
    SYLAR_ASSERT(!event_ctx.scheduler && !event_ctx.cb && !event_ctx.fiber);

    // 设置调度器和回调，如果回调函数为空，则将当前协程设置为回调
    event_ctx.scheduler = Scheduler::GetThis();
    if(cb){
        event_ctx.cb.swap(cb);
    } else {
        event_ctx.fiber = Fiber::GetThis();
        // 确保当前协程处于运行状态
        SYLAR_ASSERT2(event_ctx.fiber->getState() == Fiber::RUNNING, "state=" << event_ctx.fiber->getState());
    }
    return 0;
}

// 删除事件
bool IOManager::delEvent(int fd, Event event){
    RWMutexType::ReadLock lockR(m_mutex);
    if((int)m_fdContexts.size() <= fd){
        return false;
    }
    FdContext* fd_ctx = m_fdContexts[fd];
    lockR.unlock();

    FdContext::MutexType::Lock lock(fd_ctx->mutex);
    // 只能删除注册过的事件
    if(!(fd_ctx->events & event)){
        return false;
    }

    // 清除指定的事件，表示不关心这个事件了，如果清除之后结果为0（没有监听任何事件），则从epoll_wait中删除该文件描述符
    Event new_events = (Event)(fd_ctx->events & ~event);
    int op = new_events ? EPOLL_CTL_MOD : EPOLL_CTL_DEL;
    epoll_event epEvent;
    epEvent.events = EPOLLET | new_events;
    epEvent.data.ptr = fd_ctx;

    int rt = epoll_ctl(m_epfd, op, fd, &epEvent);
    if(rt){
        SYLAR_LOG_ERROR(g_logger) << "epoll_ctl(" << m_epfd << ", "
                                  << op << ", " << fd << ", " << (EPOLL_EVENTS)epEvent.events << "):"
                                  << rt << " (" << errno << ") (" << strerror(errno) << ") fd_ctx->events="
                                  << (EPOLL_EVENTS)fd_ctx->events;
        return false;
    }

    // 待执行的事件数-1
    --m_pendingEventCount;
    // 重置事件上下文
    fd_ctx->events = new_events;
    FdContext::EventContext& event_ctx = fd_ctx->getEventContext(event);
    fd_ctx->resetEventContext(event_ctx);
    return true;
}

// 取消事件(如果事件注册了回调，则会进行一次回调事件)
bool IOManager::cancelEvent(int fd, Event event){
    RWMutexType::ReadLock lockR(m_mutex);
    if((int)m_fdContexts.size() <= fd){
        return false;
    }
    FdContext* fd_ctx = m_fdContexts[fd];
    lockR.unlock();

    FdContext::MutexType::Lock lock(fd_ctx->mutex);
    // 只能删除注册过的事件
    if(!(fd_ctx->events & event)){
        return false;
    }

    // 清除指定的事件，表示不关心这个事件了，如果清除之后结果为0，则从epoll_wait中删除该文件描述符
    Event new_events = (Event)(fd_ctx->events & ~event);
    int op = new_events ? EPOLL_CTL_MOD : EPOLL_CTL_DEL;
    epoll_event epEvent;
    epEvent.events = EPOLLET | new_events;
    epEvent.data.ptr = fd_ctx;

    int rt = epoll_ctl(m_epfd, op, fd, &epEvent);
    if(rt){
        SYLAR_LOG_ERROR(g_logger) << "epoll_ctl(" << m_epfd << ", "
                                  << op << ", " << fd << ", " << (EPOLL_EVENTS)epEvent.events << "):"
                                  << rt << " (" << errno << ") (" << strerror(errno) << ") fd_ctx->events="
                                  << (EPOLL_EVENTS)fd_ctx->events;
        return false;
    }

    // 删除之前触发一次事件
    fd_ctx->triggerEvent(event);
    // 待执行的事件数-1
    --m_pendingEventCount;
    return true;
}

// 取消指定fd下的所有事件
bool IOManager::cancelAll(int fd){
    RWMutexType::ReadLock lockR(m_mutex);
    if((int)m_fdContexts.size() <= fd){
        return false;
    }
    FdContext* fd_ctx = m_fdContexts[fd];
    lockR.unlock();

    FdContext::MutexType::Lock lock(fd_ctx->mutex);
    if(!fd_ctx->events){
        return false;
    }

    // 清除指定的事件，表示不关心这个事件了，如果清除之后结果为0，则从epoll_wait中删除该文件描述符
    int op = EPOLL_CTL_DEL;
    epoll_event epEvent;
    epEvent.events = 0;
    epEvent.data.ptr = fd_ctx;

    int rt = epoll_ctl(m_epfd, op, fd, &epEvent);
    if(rt){
        SYLAR_LOG_ERROR(g_logger) << "epoll_ctl(" << m_epfd << ", "
                                  << op << ", " << fd << ", " << (EPOLL_EVENTS)epEvent.events << "):"
                                  << rt << " (" << errno << ") (" << strerror(errno) << ") fd_ctx->events="
                                  << (EPOLL_EVENTS)fd_ctx->events;
        return false;
    }

    // 触发fd下所有注册的事件
    if(fd_ctx->events & READ){
        fd_ctx->triggerEvent(READ);
        --m_pendingEventCount;
    }
    if(fd_ctx->events & WRITE){
        fd_ctx->triggerEvent(WRITE);
        --m_pendingEventCount;
    }

    SYLAR_ASSERT(fd_ctx->events == 0);
    return true;
}

// 返回当前IO调度器
IOManager* IOManager::GetThis(){
    return dynamic_cast<IOManager*>(Scheduler::GetThis());
}

IOManager::FdContext::EventContext& IOManager::FdContext::getEventContext(Event event){
    switch(event){
    case IOManager::READ:
        return readCtx;
    case IOManager::WRITE:
        return writeCtx;
    default:
        SYLAR_ASSERT2(false, "getEventContext");
    }
    throw std::invalid_argument("getEventContext invaild event");
}

// 重置事件上下文
void IOManager::FdContext::resetEventContext(EventContext& ctx){
    ctx.scheduler = nullptr;
    ctx.cb = nullptr;
    ctx.fiber.reset();
}

// 触发事件
void IOManager::FdContext::triggerEvent(Event event){
    // 待触发的事件必须被注册过
    SYLAR_ASSERT(events & event);
    // 触发是一次性的，这里删除被触发的事件
    events = (Event)(events & ~event);
    
    // 将事件加入协程调度器中，等待调度
    EventContext& ctx = getEventContext(event);
    if(ctx.cb){
        ctx.scheduler->schedule(ctx.cb);
    } else {
        ctx.scheduler->schedule(ctx.fiber);
    }

    // 重置注册的event（一次性使用）
    resetEventContext(ctx);
    return;
}

// 通知调度器有任务需要调度
void IOManager::tickle(){
    // SYLAR_LOG_DEBUG(g_logger) << "tickle()";
    // 检查是否有空闲线程可供调度
    if(!hasIdleThread()){
        return;
    }
    // 向管道中写入一个数据以通知其他线程
    int rt = write(m_pipefds[1], "T", 1);
    SYLAR_ASSERT(rt == 1);
}

// 当前调度器是否已停止
bool IOManager::stopped(){
    // 没有需要执行的IO事件，也没有需要处理的Timer
    return Scheduler::stopped() && (m_pendingEventCount == 0)
            && (getNextTimer() == ~0ull);
}

// idle协程执行epoll_wait
void IOManager::idle(){
    // SYLAR_LOG_DEBUG(g_logger) << "idle start";

    // 一次epoll_wait最多监听256个就绪事件，超过该数量的事件将在下一次epoll_wait处理
    const uint64_t MAX_EVENTS = 256;
    epoll_event* events = new epoll_event[MAX_EVENTS]();
    // 为了让events能够自动释放，封装一个数组的智能指针，第二个参数为析构器。
    std::shared_ptr<epoll_event> shared_events(events, [](epoll_event* ptr){
        delete[] ptr;
    });

    // 启动idle循环
    while(true){
        // 设置idle结束条件
        if(stopped()){
            // SYLAR_LOG_DEBUG(g_logger) << "Scheduler name=" << getName() << ": idle exit";
            break;
        }


        // 阻塞在epoll_wait上监听，等待发生IO事件或定时器超时
        int events_count = 0;
        do{
            // 默认阻塞时间为5s
            static const int MAX_TIMEOUT = 5000;
            // 获取下一个定时器的时间，定时器超时时间不超过5s
            int next_timer = std::min((int)getNextTimer(), MAX_TIMEOUT);

            // epoll_wait
            events_count = epoll_wait(m_epfd, events, MAX_EVENTS, next_timer);
            // epoll_wait被系统中断时重试，否则结束监听
            // 结束监听的情况：rt>0(监听到若干事件)、rt==0(没有事件)、其他错误情况
            if(events_count < 0 && errno == EINTR){
                continue;
            } else {
                break;
            }
        } while(true);

        // 调度定时器任务
        std::vector<std::function<void()>> cbs;
        listExpireCb(cbs);
        if(!cbs.empty()){
            schedule(cbs.begin(), cbs.end());
            cbs.clear();
        }

        // 调度IO任务
        // 遍历所有epoll监听到的事件
        for(int i = 0; i < events_count; ++i){
            epoll_event& event = events[i];

            // 监听到的事件是管道读端的情况：
            if(event.data.fd == m_pipefds[0]){
                // ticklefd[0]用于通知协程调度，这时只需要把管道里的内容读完即可（内容仅作为通知，没有实际意义）
                uint8_t dummy[256];
                // ET模式下必须用while读取干净
                while(read(m_pipefds[0], dummy, sizeof(dummy)) > 0);
                // 检查下一个监听到的事件
                continue;
            }

            // 监听到的事件是常规I/O事件的情况，根据epoll_event的私有指针找到对应的FdContext，进行事件处理
            FdContext* fd_ctx = (FdContext*)event.data.ptr;
            // 上锁
            FdContext::MutexType::Lock lock(fd_ctx->mutex);
            // 将所有事件类型都归类到 EPOLLIN 和 EPOLLOUT 两种事件下
            // EPOLLERR: 出错，比如写读端已经关闭的pipe
            // EPOLLHUP: 套接字对端关闭
            if(event.events & (EPOLLERR | EPOLLHUP)){
                event.events |= (EPOLLIN | EPOLLOUT) & fd_ctx->events;
            }
            // 实际需要执行的事件类型，将EPOLL事件分类到READ和WRITE两种事件下
            int real_event = NONE;
            if(event.events & EPOLLIN){
                real_event |= READ;
            }
            if(event.events & EPOLLOUT){
                real_event |= WRITE;
            }
            // 只执行注册过的事件
            if((real_event & fd_ctx->events) == NONE){
                continue;
            }

            // 剔除本次处理的事件，将剩余未处理的事件重新加入epoll_wait（剔除操作与cancelEvent类似）
            int left_event = (fd_ctx->events & ~real_event);
            int op = left_event ? EPOLL_CTL_MOD : EPOLL_CTL_DEL;
            // 复用event
            event.events = EPOLLET | left_event;

            int rt2 = epoll_ctl(m_epfd, op, fd_ctx->fd, &event);
            if(rt2){
                SYLAR_LOG_ERROR(g_logger) << "epoll_ctl(" << m_epfd << ", "
                                            << op << ", " << fd_ctx->fd << ", " << (EPOLL_EVENTS)event.events << "):"
                                            << rt2 << " (" << errno << ") (" << strerror(errno) << ") fd_ctx->events="
                                            << (EPOLL_EVENTS)fd_ctx->events;
                continue;
            }

            // 处理已经发生的事件，即让调度器调度指定的函数或协程
            if(real_event & READ){
                fd_ctx->triggerEvent(READ);
                --m_pendingEventCount;
            }
            if(real_event & WRITE){
                fd_ctx->triggerEvent(WRITE);
                --m_pendingEventCount;
            }
        }
        
        // 处理完epoll监听到的所有事件后，idle协程yield让出执行权
        Fiber::ptr cur = Fiber::GetThis();
        auto raw_ptr = cur.get();
        cur.reset();

        // yield后回到调度协程，由调度协程开始调度，让子协程执行添加的事件
        // （调度协程运行Scheduler::run()，让子协程处理添加的事件）
        raw_ptr->yield();
        // 下一次resume后从while开头处重新开始 <epoll_wait监听-遍历event处理> 的流程
    }
}

void IOManager::onTimerInsertAtFront(){
    tickle();
}


}