cmake_minimum_required(VERSION 3.18)
project(hide_lsp_io CXX)

set(CMAKE_CXX_STANDARD 17)

set(DOBBY_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(DOBBY_BUILD_TEST OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/Dobby)

add_library(hide_lsp_io SHARED native.cpp)

target_include_directories(hide_lsp_io PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/Dobby/include
)

target_link_libraries(hide_lsp_io
    dobby
    log
    dl
)
