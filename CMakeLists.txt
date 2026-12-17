cmake_minimum_required(VERSION 3.25)
project(ProjetoXY VERSION 0.15.3 LANGUAGES CXX)

option(XY_BUILD_INTEGRATION "Build the Godot GDExtension" ON)
option(XY_BUILD_TESTS "Build the engine tests" ON)
option(XY_BUILD_BENCHMARKS "Build the engine benchmarks" ON)
set(XY_TOOLS "${PROJECT_SOURCE_DIR}/.tools" CACHE PATH "Project tool directory")
set(XY_VCPKG_PREFIX "${XY_TOOLS}/vcpkg/installed/x64-mingw-static" CACHE PATH "Existing vcpkg installation prefix")

add_library(xy_engine STATIC
    engine/chemistry/catalog.cpp
    engine/chemistry/network.cpp engine/chemistry/biocatalog.cpp engine/chemistry/biochemistry.cpp engine/chemistry/cells.cpp engine/chemistry/metabolism.cpp
    engine/environment/air.cpp engine/environment/water.cpp engine/environment/climate.cpp engine/environment/soil.cpp engine/environment/biomes.cpp engine/environment/habitat.cpp engine/environment/pixel_art.cpp engine/environment/drainage.cpp engine/environment/frontier.cpp engine/environment/geochemistry.cpp
    engine/physics/solar.cpp
    engine/resources/estimator.cpp
    engine/resources/machine.cpp
    engine/resources/history.cpp
    engine/core/seed.cpp
    engine/geology/strata.cpp
    engine/materials/material_catalog.cpp
    engine/persistence/archive.cpp
    engine/persistence/repository.cpp
    engine/persistence/snapshot.cpp
    engine/physics/heat_transfer.cpp
    engine/physics/mechanics.cpp
    engine/physics/matter.cpp
    engine/physics/terrain.cpp
    engine/physics/thermal_state.cpp
    engine/physics/thermodynamics.cpp
    engine/simulation/clock.cpp
    engine/simulation/realtime.cpp
    engine/simulation/scheduler.cpp
    engine/simulation/simulation.cpp
    engine/spatial/grid.cpp
    engine/world/generation/geography.cpp
    engine/world/generation/hydrology.cpp
    engine/world/generation/terrain_generator.cpp
    engine/world/terrain/world.cpp)
target_compile_features(xy_engine PUBLIC cxx_std_20)
find_package(unofficial-sqlite3 CONFIG REQUIRED PATHS "${XY_VCPKG_PREFIX}" NO_DEFAULT_PATH)
find_package(zstd CONFIG REQUIRED PATHS "${XY_VCPKG_PREFIX}" NO_DEFAULT_PATH)
target_link_libraries(xy_engine PRIVATE unofficial::sqlite3::sqlite3 zstd::libzstd)
if(WIN32)
    target_link_libraries(xy_engine PRIVATE dxgi psapi advapi32)
endif()
set_target_properties(xy_engine PROPERTIES CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_include_directories(xy_engine PUBLIC "${PROJECT_SOURCE_DIR}")
target_include_directories(xy_engine SYSTEM PRIVATE "${XY_TOOLS}/fastnoiselite")
if(NOT EXISTS "${XY_TOOLS}/fastnoiselite/FastNoiseLite.h")
    message(FATAL_ERROR "FastNoiseLite 1.1.1 was not found in XY_TOOLS")
endif()
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(xy_engine PRIVATE -Wall -Wextra -Wpedantic)
    # FastNoiseLite hashes coordinates using signed integer wraparound.
    set_source_files_properties(engine/world/generation/terrain_generator.cpp engine/world/generation/geography.cpp
        engine/geology/strata.cpp
        PROPERTIES COMPILE_OPTIONS "-fwrapv;-ffp-contract=off")
    set_source_files_properties(engine/chemistry/network.cpp engine/chemistry/biocatalog.cpp engine/chemistry/biochemistry.cpp engine/chemistry/cells.cpp engine/chemistry/metabolism.cpp engine/environment/air.cpp engine/environment/water.cpp engine/environment/climate.cpp engine/environment/soil.cpp engine/environment/biomes.cpp engine/environment/habitat.cpp engine/environment/pixel_art.cpp engine/environment/drainage.cpp engine/environment/frontier.cpp engine/environment/geochemistry.cpp engine/physics/solar.cpp engine/physics/thermodynamics.cpp PROPERTIES COMPILE_OPTIONS "-ffp-contract=off")
endif()

if(XY_BUILD_INTEGRATION)
    if(NOT MINGW OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
        message(FATAL_ERROR "The prepared Godot bindings require MinGW-w64 x64")
    endif()
    set(godot_cpp_build "${XY_TOOLS}/godot-cpp-build")
    set(godot_cpp_library "${godot_cpp_build}/bin/libgodot-cpp.windows.template_debug.x86_64.a")
    if(NOT EXISTS "${godot_cpp_library}")
        message(FATAL_ERROR "The prebuilt godot-cpp 10.0.0 bindings for Godot 4.8 were not found")
    endif()
    add_library(xy_godot_cpp STATIC IMPORTED)
    set_target_properties(xy_godot_cpp PROPERTIES
        IMPORTED_LOCATION "${godot_cpp_library}"
        INTERFACE_INCLUDE_DIRECTORIES "${XY_TOOLS}/godot-cpp/include;${godot_cpp_build}/gen/include"
        INTERFACE_COMPILE_DEFINITIONS "GDEXTENSION;DEBUG_ENABLED;THREADS_ENABLED;WINDOWS_ENABLED")
    add_library(xy_integration SHARED integration/godot/xy_world.cpp integration/godot/process.cpp)
    target_link_libraries(xy_integration PRIVATE xy_engine xy_godot_cpp psapi)
    target_link_options(xy_integration PRIVATE -static-libgcc -static-libstdc++)
    set_target_properties(xy_integration PROPERTIES
        PREFIX ""
        OUTPUT_NAME "xy_integration_${PROJECT_VERSION_MAJOR}_${PROJECT_VERSION_MINOR}_${PROJECT_VERSION_PATCH}"
        RUNTIME_OUTPUT_DIRECTORY "${PROJECT_SOURCE_DIR}/game/bin")
    get_filename_component(mingw_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
    add_custom_command(TARGET xy_integration POST_BUILD
        BYPRODUCTS "${PROJECT_SOURCE_DIR}/game/bin/libwinpthread-1.dll"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${mingw_bin}/libwinpthread-1.dll" "$<TARGET_FILE_DIR:xy_integration>")
endif()

add_executable(xy_metabench benchmarks/metabolism.cpp)
target_link_libraries(xy_metabench PRIVATE xy_engine)
add_executable(xy_cellbench benchmarks/cells.cpp)
target_link_libraries(xy_cellbench PRIVATE xy_engine)
add_executable(xy_biobench benchmarks/biochemistry.cpp)
target_link_libraries(xy_biobench PRIVATE xy_engine)
add_executable(xy_bio_idle benchmarks/bio_idle.cpp)
target_link_libraries(xy_bio_idle PRIVATE xy_engine)
add_executable(xy_survey benchmarks/survey.cpp)
target_link_libraries(xy_survey PRIVATE xy_engine)
add_executable(xy_annual benchmarks/annual.cpp)
target_link_libraries(xy_annual PRIVATE xy_engine)
add_executable(xy_headless benchmarks/headless.cpp)
target_link_libraries(xy_headless PRIVATE xy_engine)

if(XY_BUILD_TESTS)
    enable_testing()
    find_package(GTest CONFIG REQUIRED PATHS "${XY_VCPKG_PREFIX}" NO_DEFAULT_PATH)
    add_executable(xy_tests tests/engine_tests.cpp tests/matter_tests.cpp tests/physics_tests.cpp tests/thermal_tests.cpp
        tests/persistence_tests.cpp tests/chemistry_tests.cpp tests/solar_tests.cpp tests/air_tests.cpp tests/water_tests.cpp tests/climate_tests.cpp tests/soil_tests.cpp tests/biomes_tests.cpp tests/consolidation_tests.cpp tests/worlds_tests.cpp tests/cycles_tests.cpp tests/biochemistry_tests.cpp tests/cell_tests.cpp tests/metabolism_tests.cpp)
    target_link_libraries(xy_tests PRIVATE xy_engine GTest::gtest_main unofficial::sqlite3::sqlite3)
    include(GoogleTest)
    gtest_discover_tests(xy_tests DISCOVERY_MODE PRE_TEST)
endif()

if(XY_BUILD_BENCHMARKS)
    find_package(benchmark CONFIG REQUIRED PATHS "${XY_VCPKG_PREFIX}" NO_DEFAULT_PATH)
    add_executable(xy_benchmarks benchmarks/terrain_benchmarks.cpp benchmarks/physics_benchmarks.cpp
        benchmarks/thermal_benchmarks.cpp benchmarks/persistence_benchmarks.cpp benchmarks/chemistry_benchmarks.cpp benchmarks/solar_benchmarks.cpp benchmarks/environment.cpp)
    target_link_libraries(xy_benchmarks PRIVATE xy_engine benchmark::benchmark_main)
endif()
