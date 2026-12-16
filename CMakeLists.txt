cmake_minimum_required(VERSION 3.16)
project(RoutingSimulation CXX)

# 1. Chan build truc tiep tai thu muc goc du an (tranh sinh file rac)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
    message(FATAL_ERROR "Khong build truc tiep trong thu muc goc! Hay dung: cmake -S . -B build")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 2. Thong nhat 3 che do: Debug, Test, Release (cho ca Multi-config va Single-config)
if(CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_CONFIGURATION_TYPES "Debug;Test;Release" CACHE STRING "Build modes" FORCE)
    set(CMAKE_CXX_FLAGS_TEST "${CMAKE_CXX_FLAGS_DEBUG}" CACHE STRING "" FORCE)
    set(CMAKE_EXE_LINKER_FLAGS_TEST "${CMAKE_EXE_LINKER_FLAGS_DEBUG}" CACHE STRING "" FORCE)
    set(CMAKE_SHARED_LINKER_FLAGS_TEST "${CMAKE_SHARED_LINKER_FLAGS_DEBUG}" CACHE STRING "" FORCE)
    if(CMAKE_BUILD_TYPE)
        message(STATUS "Multi-config mode (chon luc build qua --config; bo qua CMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE})")
    endif()
elseif(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Build mode (Debug, Test, Release)" FORCE)
endif()

# 3. Thong nhat thu muc dau ra: file chay luon nam trong build/
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
foreach(CFG IN ITEMS DEBUG TEST RELEASE RELWITHDEBINFO MINSIZEREL)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${CFG} "${CMAKE_BINARY_DIR}")
endforeach()

# 4. Tu dong nhan dien trinh bien dich (MSVC / G++ / Clang)
message(STATUS "Compiler: ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}")

if(MSVC)
    add_compile_options(
        /utf-8
        "$<$<OR:$<CONFIG:Debug>,$<CONFIG:Test>>:/W4;/WX>"
        "$<$<CONFIG:Release>:/W4>"
    )
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(
        -pedantic -Wall -Wextra -Wnon-virtual-dtor
        "$<$<OR:$<CONFIG:Debug>,$<CONFIG:Test>>:-Wshadow;-Wconversion;-Werror;-g;-O0>"
        "$<$<CONFIG:Release>:-O3;-DNDEBUG>"
    )
else()
    message(WARNING "Trinh bien dich chua co cau hinh co rieng: ${CMAKE_CXX_COMPILER_ID}")
endif()

# 5. Quet ma nguon
file(GLOB_RECURSE CORE_SOURCES "src/*.cpp")
list(REMOVE_ITEM CORE_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp")
file(GLOB_RECURSE CORE_HEADERS "include/*.hpp")

# 6. Target chinh: RoutingSimulation
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp")
    add_executable(RoutingSimulation src/main.cpp ${CORE_SOURCES} ${CORE_HEADERS})
    target_include_directories(RoutingSimulation PRIVATE
        include
        include/management
        include/routing
        include/core
    )
endif()

# 7. Target kiem thu tu dong: test_app + CTest
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_main.cpp")
    add_executable(test_app tests/test_main.cpp ${CORE_SOURCES} ${CORE_HEADERS})
    target_include_directories(test_app PRIVATE
        include
        include/management
        include/routing
        include/core
    )
    enable_testing()
    add_test(NAME AutoTests COMMAND test_app WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
endif()