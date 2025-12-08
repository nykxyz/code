cmake_minimum_required(VERSION 3.16)
project(DCE_Receivers CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra -Wpedantic -Werror)
    add_compile_options(-O3)
elseif(MSVC)
    add_compile_options(/W4 /WX)
endif()

# Find threading library
find_package(Threads REQUIRED)

# Add subdirectories (optional, may have compilation issues)
if(NOT SKIP_ARRAY_DEMO)
    add_subdirectory(ds/array)
endif()

# Data structure demo (optional, may have compilation issues)
if(NOT SKIP_DEMO)
    add_executable(data_structures_demo ds/main.cpp)
endif()

# DCE Receivers
add_executable(dce_l1_receiver ds/dce_l1_receiver.cpp)
target_include_directories(dce_l1_receiver PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/ds)
target_link_libraries(dce_l1_receiver PRIVATE Threads::Threads)

add_executable(dce_l2_receiver ds/dce_l2_receiver.cpp)
target_include_directories(dce_l2_receiver PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/ds)
target_link_libraries(dce_l2_receiver PRIVATE Threads::Threads)
