cmake_minimum_required(VERSION 3.18)
project(hide_lsp_io C CXX)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wno-error=declaration-after-statement")

set(CMAKE_CXX_STANDARD 17)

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
    message(STATUS "Found CMakeLists:")
    foreach(p ${SHADOWHOOK_CMAKE})
        message(STATUS "  ${p}")
    endforeach()
    message(FATAL_ERROR "ShadowHook library CMakeLists not found")
endif()

get_filename_component(SHADOWHOOK_CMAKE_DIR "${SHADOWHOOK_LIB_CMAKE}" DIRECTORY)
message(STATUS "Using ShadowHook library CMake: ${SHADOWHOOK_LIB_CMAKE}")
add_subdirectory("${SHADOWHOOK_CMAKE_DIR}" "${CMAKE_BINARY_DIR}/shadowhook_build")
if(TARGET shadowhook)
    target_link_options(shadowhook PRIVATE -Wl,--undefined-version)
elseif(TARGET shadowhook_static)
    target_link_options(shadowhook_static PRIVATE -Wl,--undefined-version)
endif()
if(TARGET shadowhook)
    target_link_libraries(shadowhook log dl)
elseif(TARGET shadowhook_static)
    target_link_libraries(shadowhook_static log dl)
endif()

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
