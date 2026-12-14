cmake_minimum_required(VERSION 3.25)
project(Eldoria VERSION 0.1.0 DESCRIPTION "Eldoria living-world simulation" LANGUAGES CXX)
option(ELDORIA_BUILD_TESTS "Build Eldoria automated tests" ON)
option(ELDORIA_BUILD_BENCHMARKS "Build opt-in simulation benchmarks" OFF)

add_library(eldoria_core INTERFACE)
add_library(eldoria::core ALIAS eldoria_core)
target_compile_features(eldoria_core INTERFACE cxx_std_20)
target_include_directories(eldoria_core INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

add_library(eldoria_world INTERFACE)
add_library(eldoria::world ALIAS eldoria_world)
target_link_libraries(eldoria_world INTERFACE eldoria::core)

add_library(eldoria_ecology src/ecology/species_catalog.cpp
    src/ecology/ecology_state.cpp)
add_library(eldoria::ecology ALIAS eldoria_ecology)
target_link_libraries(eldoria_ecology PUBLIC eldoria::core)
target_compile_features(eldoria_ecology PUBLIC cxx_std_20)
set_target_properties(eldoria_ecology PROPERTIES CXX_EXTENSIONS OFF)

add_library(eldoria_generation
    src/generation/generation_graph.cpp
    src/generation/macro_geography.cpp
    src/generation/climate_fields.cpp
    src/generation/climate_precipitation.cpp
    src/generation/biome_classification.cpp
    src/generation/climate_biomes.cpp
    src/ecology/ecology_generation.cpp
)
add_library(eldoria::generation ALIAS eldoria_generation)
target_link_libraries(eldoria_generation PUBLIC eldoria::world eldoria::ecology)
target_compile_features(eldoria_generation PUBLIC cxx_std_20)
set_target_properties(eldoria_generation PROPERTIES CXX_EXTENSIONS OFF)


add_executable(eldoria_app src/app/main.cpp)
target_link_libraries(eldoria_app PRIVATE eldoria::core)
target_compile_features(eldoria_app PRIVATE cxx_std_20)
set_target_properties(eldoria_app PROPERTIES CXX_EXTENSIONS OFF)

add_library(eldoria_simulation
    src/simulation/ecology_simulation.cpp
    src/simulation/persistence/ecology_snapshot_participant.cpp
    src/simulation/simulation_pipeline.cpp
    src/simulation/simulation_runtime.cpp
    src/simulation/time_skip_controller.cpp
    src/simulation/world_calendar.cpp
    src/simulation/persistence/save_game.cpp
    src/simulation/persistence/world_session.cpp
    src/simulation/gy09_world_context.cpp
    src/simulation/persistence/gy09_world_session.cpp
    src/simulation/persistence/snapshot_participant.cpp
)
add_library(eldoria::simulation ALIAS eldoria_simulation)
target_link_libraries(eldoria_simulation PUBLIC eldoria::core eldoria::ecology eldoria::generation)
target_compile_features(eldoria_simulation PUBLIC cxx_std_20)
target_compile_definitions(eldoria_simulation PUBLIC "ELDORIA_VERSION=\"${PROJECT_VERSION}\"")
set_target_properties(eldoria_simulation PROPERTIES CXX_EXTENSIONS OFF)

add_library(eldoria_resources src/resources/natural_resources.cpp src/resources/natural_resources_persistence.cpp\n    src/resources/gy09_global_daily_barrier.cpp)
add_library(eldoria::resources ALIAS eldoria_resources)
target_link_libraries(eldoria_resources PUBLIC eldoria::core eldoria::generation eldoria::simulation)
target_compile_features(eldoria_resources PUBLIC cxx_std_20)
set_target_properties(eldoria_resources PROPERTIES CXX_EXTENSIONS OFF)

if(ELDORIA_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
