cmake_minimum_required(VERSION 3.18)
project(hide_lsp_io CXX)

set(CMAKE_CXX_STANDARD 17)

file(GLOB_RECURSE SHADOWHOOK_CMAKE "third_party/shadowhook/CMakeLists.txt")
if(NOT SHADOWHOOK_CMAKE)
    message(FATAL_ERROR "ShadowHook CMakeLists.txt not found")
endif()

set(SHADOWHOOK_CMAKE_FILE "")
foreach(p ${SHADOWHOOK_CMAKE})
    if(p MATCHES "/shadowhook/")
        set(SHADOWHOOK_CMAKE_FILE "${p}")
        break()
    endif()
endforeach()
if(SHADOWHOOK_CMAKE_FILE STREQUAL "")
    list(GET SHADOWHOOK_CMAKE 0 SHADOWHOOK_CMAKE_FILE)
endif()

get_filename_component(SHADOWHOOK_CMAKE_DIR "${SHADOWHOOK_CMAKE_FILE}" DIRECTORY)
message(STATUS "Using ShadowHook CMake: ${SHADOWHOOK_CMAKE_FILE}")

add_subdirectory("${SHADOWHOOK_CMAKE_DIR}" "${CMAKE_BINARY_DIR}/shadowhook_build")

file(GLOB_RECURSE SHADOWHOOK_HEADER "third_party/shadowhook/shadowhook.h")
if(NOT SHADOWHOOK_HEADER)
    message(FATAL_ERROR "shadowhook.h not found")
endif()
list(GET SHADOWHOOK_HEADER 0 SHADOWHOOK_HEADER_FILE)
get_filename_component(SHADOWHOOK_INCLUDE_DIR "${SHADOWHOOK_HEADER_FILE}" DIRECTORY)

add_library(hide_lsp_io SHARED native.cpp)

target_include_directories(hide_lsp_io PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${SHADOWHOOK_INCLUDE_DIR}
)

if(TARGET shadowhook)
    set(SHADOWHOOK_TARGET shadowhook)
elseif(TARGET shadowhook_static)
    set(SHADOWHOOK_TARGET shadowhook_static)
else()
    message(FATAL_ERROR "ShadowHook library target not found")
endif()

target_link_libraries(hide_lsp_io
    ${SHADOWHOOK_TARGET}
    log
    dl
)
