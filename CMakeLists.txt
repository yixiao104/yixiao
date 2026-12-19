cmake_minimum_required(VERSION 3.18)
project(hide_lsp_io C CXX ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wno-error=declaration-after-statement")
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

set(SHADOWHOOK_BUILD_STATIC ON CACHE BOOL "" FORCE)
set(SHADOWHOOK_BUILD_SHARED ON CACHE BOOL "" FORCE)

file(GLOB_RECURSE SHADOWHOOK_CMAKE "third_party/shadowhook/CMakeLists.txt")

set(SHADOWHOOK_LIB_CMAKE "")
foreach(p ${SHADOWHOOK_CMAKE})
    file(READ "${p}" _content)
    if(_content MATCHES "add_library" AND _content MATCHES "shadowhook" AND NOT _content MATCHES "find_package\\(shadowhook")
        set(SHADOWHOOK_LIB_CMAKE "${p}")
        break()
    endif()
endforeach()

if(SHADOWHOOK_LIB_CMAKE STREQUAL "")
    message(FATAL_ERROR "ShadowHook library CMakeLists not found")
endif()

get_filename_component(SHADOWHOOK_CMAKE_DIR "${SHADOWHOOK_LIB_CMAKE}" DIRECTORY)
add_subdirectory("${SHADOWHOOK_CMAKE_DIR}" "${CMAKE_BINARY_DIR}/shadowhook_build" EXCLUDE_FROM_ALL)

if(NOT TARGET shadowhook)
    message(FATAL_ERROR "ShadowHook target not found")
endif()

get_target_property(SHADOWHOOK_SOURCES shadowhook SOURCES)
get_target_property(SHADOWHOOK_INC shadowhook INCLUDE_DIRECTORIES)
get_target_property(SHADOWHOOK_DEF shadowhook COMPILE_DEFINITIONS)
get_target_property(SHADOWHOOK_OPT shadowhook COMPILE_OPTIONS)

set(SHADOWHOOK_ABS_SOURCES "")
foreach(src ${SHADOWHOOK_SOURCES})
    if(IS_ABSOLUTE "${src}")
        list(APPEND SHADOWHOOK_ABS_SOURCES "${src}")
    else()
        list(APPEND SHADOWHOOK_ABS_SOURCES "${SHADOWHOOK_CMAKE_DIR}/${src}")
    endif()
endforeach()

file(GLOB_RECURSE SHADOWHOOK_HEADER "third_party/shadowhook/shadowhook.h")
if(NOT SHADOWHOOK_HEADER)
    message(FATAL_ERROR "shadowhook.h not found")
endif()
list(GET SHADOWHOOK_HEADER 0 SHADOWHOOK_HEADER_FILE)
get_filename_component(SHADOWHOOK_INCLUDE_DIR "${SHADOWHOOK_HEADER_FILE}" DIRECTORY)
get_filename_component(SHADOWHOOK_INCLUDE_PARENT "${SHADOWHOOK_INCLUDE_DIR}" DIRECTORY)

add_library(shadowhook_static_local STATIC ${SHADOWHOOK_ABS_SOURCES})

target_include_directories(shadowhook_static_local PRIVATE
    ${SHADOWHOOK_INCLUDE_DIR}
    ${SHADOWHOOK_INCLUDE_PARENT}
)

if(SHADOWHOOK_INC AND NOT "${SHADOWHOOK_INC}" MATCHES "NOTFOUND")
    target_include_directories(shadowhook_static_local PRIVATE ${SHADOWHOOK_INC})
endif()
if(SHADOWHOOK_DEF AND NOT "${SHADOWHOOK_DEF}" MATCHES "NOTFOUND")
    target_compile_definitions(shadowhook_static_local PRIVATE ${SHADOWHOOK_DEF})
endif()
if(SHADOWHOOK_OPT AND NOT "${SHADOWHOOK_OPT}" MATCHES "NOTFOUND")
    target_compile_options(shadowhook_static_local PRIVATE ${SHADOWHOOK_OPT})
endif()

set_target_properties(shadowhook_static_local PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(hide_lsp_io SHARED native.cpp)

target_include_directories(hide_lsp_io PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${SHADOWHOOK_INCLUDE_DIR}
)

target_link_libraries(hide_lsp_io
    shadowhook_static_local
    log
    dl
)
