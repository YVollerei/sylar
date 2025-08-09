#pragma once

#include <unistd.h>
#include <time.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <stdint.h>


namespace sylar{

// 当前线程是否启用hook
bool is_hook_enable();

// 设置当前线程的hook状态
void set_hook_enable(bool flag);

// 初始化hook
void hook_init();

}



// extern "C"主要用于禁止名称修饰，确保符号兼容性。它能确保hook模块正确替代目标程序中的函数
extern "C"{

// 1. 定义一个与被hook函数的函数签名相同的函数指针类型
// 2. 外部声明一个上述类型的函数指针对象，该对象用于存放旧的接口实现。想要使用旧接口，调用该对象就行了

// sleep
using sleep_fun = unsigned int(*)(unsigned int seconds);
extern sleep_fun sleep_f;

using usleep_fun = int(*)(useconds_t usec);
extern usleep_fun usleep_f;

using nanosleep_fun = int(*)(const struct timespec *req, struct timespec *rem);
extern nanosleep_fun nanosleep_f;

// socket
using socket_fun = int(*)(int domain, int type, int protocol);
extern socket_fun socket_f;

using connect_fun = int(*)(int sockfd, const struct sockaddr *addr, socklen_t addrlen);
extern connect_fun connect_f;
extern int connect_with_timeout(int sockfd, const struct sockaddr *addr, socklen_t addrlen, uint64_t timeout_ms);

using accept_fun = int(*)(int sockfd, struct sockaddr *addr, socklen_t *addrlen);
extern accept_fun accept_f;

// read
using read_fun = ssize_t(*)(int fd, void *buf, size_t count);
extern read_fun read_f;

using readv_fun = ssize_t(*)(int fd, const struct iovec *iov, int iovcnt);
extern readv_fun readv_f;

using recv_fun = ssize_t(*)(int sockfd, void *buf, size_t len, int flags);
extern recv_fun recv_f;

using recvfrom_fun = ssize_t(*)(int sockfd, void *buf, size_t len, int flags, struct sockaddr *src_addr, socklen_t *addrlen);
extern recvfrom_fun recvfrom_f;

using recvmsg_fun = ssize_t(*)(int sockfd, struct msghdr *msg, int flags);
extern recvmsg_fun recvmsg_f;

// write
using write_fun = ssize_t(*)(int fd, const void *buf, size_t count);
extern write_fun write_f;

using writev_fun = ssize_t(*)(int fd, const struct iovec *iov, int iovcnt);
extern writev_fun writev_f;

using send_fun = ssize_t(*)(int sockfd, const void *buf, size_t len, int flags);
extern send_fun send_f;

using sendto_fun = ssize_t(*)(int sockfd, const void *buf, size_t len, int flags, const struct sockaddr *dest_addr, socklen_t addrlen);
extern sendto_fun sendto_f;

using sendmsg_fun = ssize_t(*)(int sockfd, const struct msghdr *msg, int flags);
extern sendmsg_fun sendmsg_f;


using close_fun = int(*)(int fd);
extern close_fun close_f;

// socketop
using fcntl_fun = int(*)(int fd, int cmd, ... /* arg */ );
extern fcntl_fun fcntl_f;

using ioctl_fun = int(*)(int fd, unsigned long request, ...);
extern ioctl_fun ioctl_f;

// using getsockopt_fun = int(*)(int sockfd, int level, int optname, void *optval, socklen_t *optlen);
// extern getsockopt_fun getsockopt_f;

using setsockopt_fun = int(*)(int sockfd, int level, int optname, const void *optval, socklen_t optlen);
extern setsockopt_fun setsockopt_f;

}
