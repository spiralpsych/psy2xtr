cmake_minimum_required(VERSION 3.16)
project(psy2xtr LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(psy2xtr_core STATIC
    xtr.cpp
    xtr_utils.cpp
    xtr_compression.cpp
    xtr_parser.cpp
    xtr_resources.cpp
    xtr_syntax.cpp
    xtr_validate.cpp
    xtr_writer.cpp
    xtr_stream.cpp
    xtr_packing.cpp
)

# lzss is imported C-style code; keep it separate from first-party warning policy.
add_library(psy2xtr_lzss STATIC libs/lzss/lzss.cpp)
target_link_libraries(psy2xtr_core PRIVATE psy2xtr_lzss)

target_include_directories(psy2xtr_core
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
)

target_include_directories(psy2xtr_core SYSTEM PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/libs/cpp-peglib
)

add_executable(psy2xtr main.cpp)
target_link_libraries(psy2xtr PRIVATE psy2xtr_core)

function(psy2xtr_enable_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /Zc:__cplusplus)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

psy2xtr_enable_warnings(psy2xtr_core)
psy2xtr_enable_warnings(psy2xtr)
if(MSVC)
    target_compile_definitions(psy2xtr_core PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
