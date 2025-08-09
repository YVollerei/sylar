# 添加可执行文件
add_executable(test_http test_http.cpp)
add_executable(test_http_parser test_http_parser.cpp)


# 链接所需的库
target_link_libraries(test_http sylar_core)
target_link_libraries(test_http_parser sylar_core)