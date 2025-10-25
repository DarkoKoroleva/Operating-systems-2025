cmake_minimum_required(VERSION 3.16)

add_executable(lab1
    src/main.cpp
    src/daemon.cpp
    src/daemon.h
    src/config.cpp
    src/config.h
)

if(UNIX)
    target_compile_definitions(lab1 PRIVATE _GNU_SOURCE)
    target_link_libraries(lab1 PRIVATE pthread)
endif()

# чтобы конфиг искался
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/config.ini
    ${CMAKE_CURRENT_BINARY_DIR}/config.ini COPYONLY
)
