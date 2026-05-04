cmake_minimum_required(VERSION 3.16)
project(InfoStream VERSION 0.1.0 LANGUAGES CXX)

# ============================================================================
# C++ 标准
# ============================================================================
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ============================================================================
# 头文件路径
# ============================================================================
include_directories(${CMAKE_SOURCE_DIR}/include)

# ============================================================================
# 第三方依赖
# ============================================================================

# MySQL
find_package(PkgConfig)
if(PKG_CONFIG_FOUND)
    pkg_check_modules(MYSQL REQUIRED mysqlclient)
else()
    find_path(MYSQL_INCLUDE_DIR mysql/mysql.h)
    find_library(MYSQL_LIBRARY mysqlclient)
    if(MYSQL_INCLUDE_DIR AND MYSQL_LIBRARY)
        set(MYSQL_INCLUDE_DIRS ${MYSQL_INCLUDE_DIR})
        set(MYSQL_LIBRARIES    ${MYSQL_LIBRARY})
    else()
        message(FATAL_ERROR "MySQL client library not found. Install libmysqlclient-dev")
    endif()
endif()

# libcurl (预留, 抓取模块使用)
find_package(CURL QUIET)

# ============================================================================
# 库目标 — 核心业务逻辑 lib
# ============================================================================
set(LIB_SOURCES
    # storage/
    src/storage/database.cc
    src/storage/source_repo.cc
    src/storage/item_repo.cc
    src/storage/tag_repo.cc
    src/storage/rule_repo.cc
    # service/
    src/service/source_service.cc
    src/service/item_service.cc
    src/service/tag_service.cc
    src/service/rule_service.cc
)

add_library(infostream_lib STATIC ${LIB_SOURCES})
target_include_directories(infostream_lib PUBLIC
    ${CMAKE_SOURCE_DIR}/include
    ${MYSQL_INCLUDE_DIRS}
)
target_link_libraries(infostream_lib PUBLIC
    ${MYSQL_LIBRARIES}
)
if(CURL_FOUND)
    target_link_libraries(infostream_lib PUBLIC CURL::libcurl)
endif()

# ============================================================================
# 可执行目标
# ============================================================================
add_executable(infostream src/main.cc)
target_link_libraries(infostream PRIVATE infostream_lib)

# ============================================================================
# 构建选项
# ============================================================================
if(CMAKE_BUILD_TYPE STREQUAL "Release")
    add_compile_options(-O2 -DNDEBUG)
else()
    add_compile_options(-g -O0 -Wall -Wextra)
endif()
