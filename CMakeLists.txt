cmake_minimum_required(VERSION 3.16)

project(BusStation)

find_package(Threads REQUIRED)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_path(MARIADB_INCLUDE_DIR
    NAMES mysql.h
    PATH_SUFFIXES mysql mariadb
)

find_library(MARIADB_LIBRARY
    NAMES mariadb mysqlclient
)

if(NOT MARIADB_INCLUDE_DIR OR NOT MARIADB_LIBRARY)
    message(FATAL_ERROR "MariaDB/MySQL C client library or headers not found.")
endif()

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/httplib.h" OR NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/json.hpp")
    message(FATAL_ERROR "Missing third_party headers. Run: bash third_party/fetch_dependencies.sh")
endif()

file(GLOB_RECURSE SRC_FILES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)

add_executable(${PROJECT_NAME}
    main.cpp
    ${SRC_FILES}
)

target_include_directories(${PROJECT_NAME} PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    ${MARIADB_INCLUDE_DIR}
)

target_include_directories(${PROJECT_NAME} SYSTEM PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party"
)

target_link_libraries(${PROJECT_NAME} PRIVATE
    ${MARIADB_LIBRARY}
    Threads::Threads
)

target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra)