cmake_minimum_required(VERSION 3.22)
project(Sylar)

set(CMAKE_CXX_STANDARD 17)

# 抑制 OpenSSL 弃用警告
add_definitions(-Wno-deprecated-declarations)

# 设置项目可执行文件输出的路径
set(EXECUTABLE_OUTPUT_PATH ${PROJECT_SOURCE_DIR}/bin)
# 设置项目库文件输出的路径
set(LIBRARY_OUTPUT_PATH ${PROJECT_SOURCE_DIR}/lib)

# 添加头文件路径
include_directories(${PROJECT_SOURCE_DIR}/src/sylar/include)
include_directories(${PROJECT_SOURCE_DIR}/src/http/include)
include_directories(${PROJECT_SOURCE_DIR}/src/chatroom/include)

# yaml-cpp
find_package(yaml-cpp REQUIRED)
include_directories(${YAML_CPP_INCLUDE_DIRS})

# OpenSSL
set(OPENSSL_ROOT_DIR "/usr/local")
set(OPENSSL_INCLUDE_DIR "/usr/local/include")
set(OPENSSL_CRYPTO_LIBRARY "/usr/local/lib64/libcrypto.so")
set(OPENSSL_SSL_LIBRARY "/usr/local/lib64/libssl.so")
find_package(OpenSSL REQUIRED)
include_directories(${OPENSSL_INCLUDE_DIRS})

# json-cpp
find_package(jsoncpp REQUIRED)
include_directories(${jsoncpp_INCLUDE_DIRS})

# cpr
find_package(cpr REQUIRED)
include_directories(${cpr_INCLUDE_DIRS})

# boost
# find_package(Boost REQUIRED)
# include_directories(${Boost_INCLUDE_DIRS})


# 源码目录
add_subdirectory(src)
# 测试目录
add_subdirectory(test)
# 示例目录
add_subdirectory(example)

# 添加静态库文件
add_library(sylar_core STATIC ${src_sylar} ${src_http} ${src_chatroom})


# 链接库文件
target_link_libraries(sylar_core pthread yaml-cpp ${OPENSSL_LIBRARIES} jsoncpp_lib cpr::cpr)

