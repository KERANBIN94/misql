cmake_minimum_required(VERSION 3.20)
project(misql)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 设置编译选项
if(MSVC)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /W4 /utf-8")
else()
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -g")
endif()

# 包含目录
include_directories(src)

# 公共模块
set(COMMON_SOURCES
    src/common/types.cpp
)

# SQL编译器模块
set(SQL_SOURCES
    src/sql/lexer.cpp
    src/sql/parser.cpp
    src/sql/semantic_analyzer.cpp
    src/sql/execution_plan.cpp
    src/sql/ast.cpp
)

# 存储系统模块
set(STORAGE_SOURCES
    src/storage/page_manager.cpp
    src/storage/buffer_pool.cpp
    src/storage/storage_engine.cpp
)

# 执行引擎模块
set(EXECUTION_SOURCES
    src/execution/execution_engine.cpp
)

# 目录管理模块
set(CATALOG_SOURCES
    src/catalog/catalog.cpp
    src/catalog/table_info.cpp
)

# CLI模块
set(CLI_SOURCES
    src/cli/cli.cpp
)

# 所有源文件
set(ALL_SOURCES
    ${COMMON_SOURCES}
    ${SQL_SOURCES}
    ${STORAGE_SOURCES}
    ${EXECUTION_SOURCES}
    ${CATALOG_SOURCES}
    ${CLI_SOURCES}
)

# 主执行文件
add_executable(misql src/main.cpp ${ALL_SOURCES})