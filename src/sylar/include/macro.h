#pragma once

#include <assert.h>
#include "log.h"
#include "util.h"


// LIKELY宏封装
#if defined __GNUC__ || defined __llvm__
// 告诉编译器优化,条件大概率成立
#define SYLAR_LIKELY(x) __builtin_expect(!!(x), 1)
// 告诉编译器优化,条件大概率不成立
#define SYLAR_UNLIKELY(x) __builtin_expect(!!(x), 0)
#else
#define SYLAR_LIKELY(x) (x)
#define SYLAR_LIKELY(x) (x)
#endif



// 断言宏封装
// log记录函数调用栈信息
#define SYLAR_ASSERT(x) \
    if(SYLAR_UNLIKELY(!(x))){ \
        SYLAR_LOG_ERROR(SYLAR_LOG_ROOT()) << "ASSERTION: " #x \
            << "\nbacktrace:\n" \
            << sylar::BacktraceToString(100, "    "); \
        assert(x); \
    }

// 断言宏封装，可多传入一个参数w
#define SYLAR_ASSERT2(x, w) \
    if(SYLAR_UNLIKELY(!(x))){ \
        SYLAR_LOG_ERROR(SYLAR_LOG_ROOT()) << "ASSERTION: " #x \
            << "\n" << w \
            << "\nbacktrace:\n" \
            << sylar::BacktraceToString(100, "    "); \
        assert(x); \
    }

