cmake_minimum_required(VERSION 4.2)
project(dokaponproxy C CXX)

# Need C23 for __VA_OPT__ on GCC/Clang.
# Could fix manually, but not a big deal.

if(MSVC)
    set(CMAKE_C_STANDARD 11)
else()
    set(CMAKE_C_STANDARD 23)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(
    LIBDK_SOURCES
        sources/dk/allocator.c
        sources/dk/arena.c
        sources/dk/context.c
        sources/dk/file.c
        sources/dk/intrinsics.c
        sources/dk/logger.c
        sources/dk/platform.c
        sources/dk/string.c
)

set(
    DLL_SOURCES
        sources/dll_main.c
        sources/dll/helper.c
)

add_subdirectory(libraries)

add_library(dokapon_proxy SHARED sources/proxy.def ${DLL_SOURCES} ${LIBDK_SOURCES})
target_include_directories(dokapon_proxy PUBLIC sources)
target_link_libraries(dokapon_proxy dear_bindings minhook)

add_library(dokapon_payload SHARED ${DLL_SOURCES} ${LIBDK_SOURCES})
target_include_directories(dokapon_payload PUBLIC sources)
target_link_libraries(dokapon_payload dear_bindings minhook)

add_executable(dokapon_injector sources/inject_main.c ${LIBDK_SOURCES})
target_include_directories(dokapon_injector PUBLIC sources)

if(MSVC)
    target_compile_options(dokapon_proxy    PRIVATE /Zc:preprocessor /std:c11)
    target_compile_options(dokapon_payload  PRIVATE /Zc:preprocessor /std:c11)
    target_compile_options(dokapon_injector PRIVATE /Zc:preprocessor /std:c11)
endif()
