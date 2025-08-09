# 获取当前源文件所在目录的绝对路径
get_filename_component(SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}" ABSOLUTE)
aux_source_directory(${SRC_DIR} SRC_LIST)

# 添加mongrel目录下的HTTP解析器实现文件
aux_source_directory(${SRC_DIR}/include/mongrel MONGREL_SRC_LIST)

# 合并源文件列表
list(APPEND SRC_LIST ${MONGREL_SRC_LIST})

# 使用 CACHE INTERNAL 确保变量在父级 CMake 中可见
set(src_http ${SRC_LIST} CACHE INTERNAL "Description of the variable")