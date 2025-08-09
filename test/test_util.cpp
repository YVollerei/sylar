#include "../sylar/log.h"
#include "../sylar/macro.h"


sylar::Logger::ptr g_logger = SYLAR_LOG_ROOT();

void test_assert(){
    SYLAR_ASSERT2(0 == 1, "absaas");
}


int main(){
    test_assert();

    return 0;
}
