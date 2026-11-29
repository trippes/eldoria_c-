cmake_minimum_required(VERSION 3.25)

project(Eldoria
    VERSION 0.1.0
    DESCRIPTION "Eldoria living-world simulation"
    LANGUAGES CXX
)

option(ELDORIA_BUILD_TESTS "Build Eldoria automated tests" ON)

add_library(eldoria_core
    src/core/time/world_clock.cpp
    src/simulation/simulation_runtime.cpp
)

add_library(eldoria::core ALIAS eldoria_core)

target_compile_features(eldoria_core PUBLIC cxx_std_20)
target_include_directories(eldoria_core
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

set_target_properties(eldoria_core PROPERTIES
    CXX_EXTENSIONS OFF
)

if(ELDORIA_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
