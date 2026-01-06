cmake_minimum_required(VERSION 3.10)
project(lab_ipc)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Werror")

include_directories(${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/include)

foreach(TYPE mq fifo sock)
    if(EXISTS ${CMAKE_SOURCE_DIR}/conn${TYPE}.cpp AND
            EXISTS ${CMAKE_SOURCE_DIR}/conn${TYPE}.h)

        message(STATUS "Building ${TYPE} executables")

        add_executable(host_${TYPE}
                host.cpp
                conn.cpp
                conn${TYPE}.cpp
        )
        target_compile_definitions(host_${TYPE} PRIVATE USE_${TYPE})

        add_executable(client_${TYPE}
                client.cpp
                conn.cpp
                conn${TYPE}.cpp
        )
        target_compile_definitions(client_${TYPE} PRIVATE CLIENT_USE_${TYPE})

        if(${TYPE} STREQUAL "mq")
            target_link_libraries(host_${TYPE} rt)
            target_link_libraries(client_${TYPE} rt)
        endif()
    endif()
endforeach()

get_property(targets DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY BUILDSYSTEM_TARGETS)
message(STATUS "Targets to build: ${targets}")