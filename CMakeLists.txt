cmake_minimum_required(VERSION 3.18)
project(hide_lsp_io CXX)

set(CMAKE_CXX_STANDARD 17)

add_subdirectory(third_party/shadowhook/shadowhook)

add_library(hide_lsp_io SHARED native.cpp)

target_include_directories(hide_lsp_io PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/shadowhook/shadowhook/include
)

target_link_libraries(hide_lsp_io
    shadowhook
    log
    dl
)
