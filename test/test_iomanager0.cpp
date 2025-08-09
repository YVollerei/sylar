#include "../sylar/iomanager.h"
#include "../sylar/log.h"


sylar::Logger::ptr g_logger = SYLAR_LOG_ROOT();

void test_fiber(){
    SYLAR_LOG_INFO(g_logger) << "---test---";
}


void test1(){
    sylar::IOManager iom;
    iom.schedule(&test_fiber);
}



int main(){
    test1();

    return 0;
}