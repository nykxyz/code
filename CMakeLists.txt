cmake_minimum_required(VERSION 3.15)
project(dce_receivers LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Compiler flags
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra -Wpedantic -O3)
endif()

# Find pthread
find_package(Threads REQUIRED)

# L1 Receiver executable
add_executable(dce_l1_receiver dce_l1_receiver.cpp)
target_link_libraries(dce_l1_receiver PRIVATE Threads::Threads rt)

# L2 Receiver executable
add_executable(dce_l2_receiver dce_l2_receiver.cpp)
target_link_libraries(dce_l2_receiver PRIVATE Threads::Threads rt)

# Install targets
install(TARGETS dce_l1_receiver dce_l2_receiver
        RUNTIME DESTINATION bin)

# Install configuration files
install(FILES dce_receiver.conf contract_mapping.txt
        DESTINATION etc)
