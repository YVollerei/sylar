# 添加可执行文件
add_executable(echo_server echo_server.cpp)
add_executable(chatroom_server chatroom_server.cpp)

# 链接所需的库
target_link_libraries(echo_server sylar_core)
target_link_libraries(chatroom_server sylar_core)
