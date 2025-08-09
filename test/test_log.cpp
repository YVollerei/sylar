#include <iostream>
#include <sstream>
#include <memory>
#include "../sylar/log.h"
#include "../sylar/util.h"
#include "../sylar/singleton.h"

int main(int argc, char** argv) {
    // sylar::Logger::ptr logger = std::make_shared<sylar::Logger>();
    // logger->addAppender(sylar::LogAppender::ptr(new sylar::StdoutLogAppender));

    sylar::FileLogAppender::ptr file_appender(new sylar::FileLogAppender("./log.txt"));
    sylar::LogFormatter::ptr fmt(new sylar::LogFormatter("%d%T%p%T%m%n"));
    file_appender->setFormatter(fmt);
    // logger->addAppender(file_appender);

    auto mgr = sylar::LoggerMgr::GetInstance();

    mgr->getRoot()->addAppender(file_appender);

    auto logger = mgr->getLogger("Logger01");
    logger->addAppender(std::make_shared<sylar::StdoutLogAppender>());

    std::string str("LoggerManager");

    // SYLAR_LOG_DEBUG(mgr->getRoot()) << "test " << str << " Debug";
    SYLAR_LOG_ERROR(mgr->getRoot()) << "test " << str << " Error";

    SYLAR_LOG_INFO(logger) << "test logger01";

    SYLAR_LOG_FMT_DEBUG(mgr->getRoot(), "test %s Debug <%s>", str.c_str(), "using inline and template");
    // SYLAR_LOG_FMT_ERROR(mgr->getRoot(), "test %s ERROR <%s>", str.c_str(), "using inline and template");


    // std::cout << "hello sylar log" << std::endl;

    

    return 0;
}
