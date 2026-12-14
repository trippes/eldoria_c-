include(FetchContent)
FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.8.1
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(Catch2)
list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
add_executable(eldoria_core_tests core/core_foundation_tests.cpp)
target_link_libraries(eldoria_core_tests PRIVATE eldoria::core Catch2::Catch2WithMain)
target_compile_features(eldoria_core_tests PRIVATE cxx_std_20)
set_target_properties(eldoria_core_tests PROPERTIES CXX_EXTENSIONS OFF)
include(Catch)
catch_discover_tests(eldoria_core_tests)
add_executable(eldoria_world_tests world/geography_tests.cpp)
target_link_libraries(eldoria_world_tests PRIVATE eldoria::world Catch2::Catch2WithMain)
target_compile_features(eldoria_world_tests PRIVATE cxx_std_20)
set_target_properties(eldoria_world_tests PROPERTIES CXX_EXTENSIONS OFF)
include(Catch)
catch_discover_tests(eldoria_world_tests)
add_executable(eldoria_generation_tests
    generation/generation_core_tests.cpp
    generation/macro_geography_tests.cpp
    generation/climate_config_tests.cpp
    generation/climate_fields_tests.cpp
    generation/climate_precipitation_tests.cpp
    generation/biome_classification_tests.cpp
    generation/climate_biomes_tests.cpp
)
target_link_libraries(eldoria_generation_tests PRIVATE eldoria::generation Catch2::Catch2WithMain)
target_compile_features(eldoria_generation_tests PRIVATE cxx_std_20)
set_target_properties(eldoria_generation_tests PROPERTIES CXX_EXTENSIONS OFF)
catch_discover_tests(eldoria_generation_tests)
if(ELDORIA_BUILD_BENCHMARKS)
add_executable(eldoria_macro_geography_benchmark generation/macro_geography_benchmark.cpp)
target_link_libraries(eldoria_macro_geography_benchmark PRIVATE eldoria::generation)
target_compile_features(eldoria_macro_geography_benchmark PRIVATE cxx_std_20)
set_target_properties(eldoria_macro_geography_benchmark PROPERTIES CXX_EXTENSIONS OFF)
if(WIN32)
    target_link_libraries(eldoria_macro_geography_benchmark PRIVATE Psapi)
endif()
add_executable(eldoria_climate_biomes_benchmark generation/climate_biomes_benchmark.cpp)
target_link_libraries(eldoria_climate_biomes_benchmark PRIVATE eldoria::generation)
target_compile_features(eldoria_climate_biomes_benchmark PRIVATE cxx_std_20)
set_target_properties(eldoria_climate_biomes_benchmark PROPERTIES CXX_EXTENSIONS OFF)
if(WIN32)
    target_link_libraries(eldoria_climate_biomes_benchmark PRIVATE Psapi)
endif()
endif()

add_executable(eldoria_time_tests
    simulation/world_clock_tests.cpp
    simulation/simulation_runtime_tests.cpp
    simulation/simulation_pipeline_tests.cpp
    simulation/deterministic_simulation_tests.cpp
    simulation/simulation_scheduler_tests.cpp
    simulation/scheduled_event_pipeline_tests.cpp
    simulation/world_calendar_tests.cpp
    simulation/time_skip_tests.cpp
    simulation/action_system_tests.cpp
    simulation/save_game_tests.cpp
    simulation/world_session_tests.cpp
)
target_link_libraries(eldoria_time_tests PRIVATE eldoria::simulation Catch2::Catch2WithMain)
target_compile_features(eldoria_time_tests PRIVATE cxx_std_20)
target_compile_definitions(eldoria_time_tests PRIVATE ELDORIA_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
set_target_properties(eldoria_time_tests PROPERTIES CXX_EXTENSIONS OFF)
catch_discover_tests(eldoria_time_tests)

add_executable(eldoria_ecology_tests ecology/species_catalog_tests.cpp ecology/macro_neighbor_tests.cpp)
target_link_libraries(eldoria_ecology_tests PRIVATE eldoria::ecology eldoria::generation Catch2::Catch2WithMain)
target_compile_features(eldoria_ecology_tests PRIVATE cxx_std_20)
set_target_properties(eldoria_ecology_tests PROPERTIES CXX_EXTENSIONS OFF)
catch_discover_tests(eldoria_ecology_tests)

add_executable(eldoria_ecology_state_tests ecology/ecology_state_tests.cpp)
target_link_libraries(eldoria_ecology_state_tests PRIVATE eldoria::ecology Catch2::Catch2WithMain)
target_compile_features(eldoria_ecology_state_tests PRIVATE cxx_std_20)
set_target_properties(eldoria_ecology_state_tests PROPERTIES CXX_EXTENSIONS OFF)
catch_discover_tests(eldoria_ecology_state_tests)

add_executable(eldoria_ecology_generation_tests ecology/ecology_generation_tests.cpp)
target_link_libraries(eldoria_ecology_generation_tests PRIVATE eldoria::ecology eldoria::generation Catch2::Catch2WithMain)
target_compile_features(eldoria_ecology_generation_tests PRIVATE cxx_std_20)
set_target_properties(eldoria_ecology_generation_tests PROPERTIES CXX_EXTENSIONS OFF)
catch_discover_tests(eldoria_ecology_generation_tests)

add_executable(eldoria_ecology_simulation_tests ecology/ecology_simulation_tests.cpp)
target_link_libraries(eldoria_ecology_simulation_tests PRIVATE eldoria::simulation Catch2::Catch2WithMain)
target_compile_features(eldoria_ecology_simulation_tests PRIVATE cxx_std_20)
set_target_properties(eldoria_ecology_simulation_tests PROPERTIES CXX_EXTENSIONS OFF)
catch_discover_tests(eldoria_ecology_simulation_tests)

add_executable(eldoria_ecology_persistence_tests ecology/ecology_persistence_tests.cpp)
target_link_libraries(eldoria_ecology_persistence_tests PRIVATE eldoria::simulation Catch2::Catch2WithMain)
target_compile_features(eldoria_ecology_persistence_tests PRIVATE cxx_std_20)
set_target_properties(eldoria_ecology_persistence_tests PROPERTIES CXX_EXTENSIONS OFF)
catch_discover_tests(eldoria_ecology_persistence_tests)

if(ELDORIA_BUILD_BENCHMARKS)
add_executable(eldoria_ecology_benchmark ecology/ecology_benchmark.cpp)
target_link_libraries(eldoria_ecology_benchmark PRIVATE eldoria::generation eldoria::simulation eldoria::resources)
target_compile_definitions(eldoria_ecology_benchmark PRIVATE ELDORIA_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
target_compile_features(eldoria_ecology_benchmark PRIVATE cxx_std_20)
set_target_properties(eldoria_ecology_benchmark PROPERTIES CXX_EXTENSIONS OFF)
if(WIN32)
    target_link_libraries(eldoria_ecology_benchmark PRIVATE Psapi)
endif()

endif()

add_executable(eldoria_resource_tests resources/natural_resources_tests.cpp)
target_link_libraries(eldoria_resource_tests PRIVATE eldoria::resources Catch2::Catch2WithMain)
target_compile_definitions(eldoria_resource_tests PRIVATE ELDORIA_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
target_compile_features(eldoria_resource_tests PRIVATE cxx_std_20)
set_target_properties(eldoria_resource_tests PROPERTIES CXX_EXTENSIONS OFF)
catch_discover_tests(eldoria_resource_tests)

add_executable(eldoria_gy09_association_tests simulation/local_area_macro_association_tests.cpp)
target_link_libraries(eldoria_gy09_association_tests PRIVATE eldoria::world eldoria::generation Catch2::Catch2WithMain)
target_compile_features(eldoria_gy09_association_tests PRIVATE cxx_std_20)
set_target_properties(eldoria_gy09_association_tests PROPERTIES CXX_EXTENSIONS OFF)
catch_discover_tests(eldoria_gy09_association_tests)

add_executable(eldoria_gy09_context_tests simulation/gy09_world_context_tests.cpp)
target_link_libraries(eldoria_gy09_context_tests PRIVATE eldoria::simulation eldoria::resources Catch2::Catch2WithMain)
target_compile_definitions(eldoria_gy09_context_tests PRIVATE ELDORIA_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
target_compile_features(eldoria_gy09_context_tests PRIVATE cxx_std_20)
set_target_properties(eldoria_gy09_context_tests PROPERTIES CXX_EXTENSIONS OFF)
catch_discover_tests(eldoria_gy09_context_tests)

add_executable(eldoria_gy09_lifecycle_tests simulation/regional_lifecycle_tests.cpp)
target_link_libraries(eldoria_gy09_lifecycle_tests PRIVATE eldoria::world Catch2::Catch2WithMain)
target_compile_features(eldoria_gy09_lifecycle_tests PRIVATE cxx_std_20)
set_target_properties(eldoria_gy09_lifecycle_tests PROPERTIES CXX_EXTENSIONS OFF)
catch_discover_tests(eldoria_gy09_lifecycle_tests)
