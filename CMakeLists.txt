cmake_minimum_required(VERSION 3.16)
project(Labworks CXX)

option(ENABLE_WARN_AS_ERR "Treat warnings as errors" ON)
option(ENABLE_SANITIZERS "Enable address/ub sanitizers in Debug" ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Общие warning flags
if (MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
    if (ENABLE_WARN_AS_ERR)
        add_compile_options(-Werror)
    endif()
endif()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake/modules")

add_subdirectory(lab1)
