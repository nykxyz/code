cmake_minimum_required(VERSION 3.20)
project(StrategyManagerDemo VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -Wpedantic")

include_directories(${PROJECT_SOURCE_DIR}/include)

add_library(strategy_manager
    src/StrategyManager.cpp
)

target_include_directories(strategy_manager PUBLIC
    ${PROJECT_SOURCE_DIR}/include
)

add_executable(strategy_manager_demo
    src/main.cpp
)

target_link_libraries(strategy_manager_demo
    strategy_manager
    pthread
)

enable_testing()

add_executable(test_strategy_manager
    test/test_strategy_manager.cpp
)

target_link_libraries(test_strategy_manager
    strategy_manager
    pthread
)

add_test(NAME StrategyManagerTests COMMAND test_strategy_manager)

install(TARGETS strategy_manager_demo DESTINATION bin)
install(FILES 
    include/StrategyManager.h
    include/Logger.h
    DESTINATION include
)
