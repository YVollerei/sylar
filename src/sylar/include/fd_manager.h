#pragma once

#include "mutex.h"
#include "singleton.h"
#include <vector>
#include <memory>


namespace sylar{

// 文件描述符上下文类
// 用于管理文件描述符类型（是否是socket）、是否阻塞、是否关闭、读/写超时时间
class FdCtx{
public:
    using ptr = std::shared_ptr<FdCtx>;

    FdCtx(int fd);

    ~FdCtx();

    bool isInit() const { return m_isInit; }

    bool isSocket() const { return m_isSocket; }

    bool isClose() const { return m_isClosed; }

    // 设置用户非阻塞
    void setUserNonblock(bool v){ m_usrNonblock = v; }

    // 获取用户非阻塞
    bool getUserNonblock() const { return m_usrNonblock; }

    // 设置系统非阻塞
    void setSysNonblock(bool v){ m_sysNonblock = v; }

    // 获取系统非阻塞
    bool getSysNonblock() const { return m_sysNonblock; }

    // 设置超时时间
    // type: SO_RCVTIMEO(读超时), SO_SNDTIMEO(写超时)
    void setTimeout(int type, uint64_t v);

    // 获取超时时间
    uint64_t getTimeout(int type);
    
private:
    bool init();

private:
    // 使用位域来管理一系列bool，节省空间
    bool m_isInit: 1;           // 是否初始化
    bool m_isSocket: 1;         // 是否是Socket
    bool m_sysNonblock: 1;      // 是否hook非阻塞
    bool m_usrNonblock: 1;      // 是否用户设置非阻塞
    bool m_isClosed: 1;         // 是否关闭

    int m_fd;                   // 文件描述符
    uint64_t m_recvTimeout;     // 读超时时间
    uint64_t m_sendTimeout;     // 写超时时间
};


// FdCtx管理类
class FdManager{
public:
    using RWMutexType = RWMutex;

    FdManager();

    // 获取/创建文件描述符上下文FdCtx
    // auto_create：如果不存在FdCtx则自动创建
    FdCtx::ptr get(int fd, bool auto_create = false);

    // 删除FdCtx
    void del(int fd);

private:
    RWMutexType m_mutex;
    std::vector<FdCtx::ptr> m_fds;
};

// 设置FdManager单例
using FdMgr = Singleton<FdManager>;

}
