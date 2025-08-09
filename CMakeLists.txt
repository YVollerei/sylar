cmake_minimum_required(VERSION 3.22)
project(Sylar)

set(CMAKE_CXX_STANDARD 17)

# 设置项目可执行文件输出的路径
set(EXECUTABLE_OUTPUT_PATH ${PROJECT_SOURCE_DIR}/bin)
# 设置项目库文件输出的路径
set(LIBRARY_OUTPUT_PATH ${PROJECT_SOURCE_DIR}/lib)

# 添加头文件路径
include_directories(${PROJECT_SOURCE_DIR}/src/sylar/include)
include_directories(${PROJECT_SOURCE_DIR}/src/http/include)

# yaml-cpp
find_package(yaml-cpp REQUIRED)
include_directories(${YAML_CPP_INCLUDE_DIRS})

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
add_library(sylar_core STATIC ${src_sylar} ${src_http})


# 链接库文件
target_link_libraries(sylar_core pthread yaml-cpp)

