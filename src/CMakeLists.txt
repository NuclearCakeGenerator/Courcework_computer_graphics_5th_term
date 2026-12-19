cmake_minimum_required(VERSION 3.16)

project(FallingSpheres LANGUAGES CXX)

find_package(Qt6 REQUIRED COMPONENTS Widgets)
find_package(Bullet MODULE REQUIRED)
find_package(Threads REQUIRED)

add_library(software_renderer STATIC
    renderer/SoftwareRenderer.cpp
    scene/Obstacles.cpp
    scene/Scene.cpp
)
target_include_directories(software_renderer PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(software_renderer PUBLIC cxx_std_20)
target_link_libraries(software_renderer PRIVATE Threads::Threads)
set_target_properties(software_renderer PROPERTIES CXX_EXTENSIONS OFF)

add_library(physics_simulation STATIC simulation/BulletSimulation.cpp)
target_include_directories(physics_simulation SYSTEM PRIVATE ${BULLET_INCLUDE_DIRS})
target_link_libraries(physics_simulation
    PUBLIC software_renderer
    PRIVATE ${BULLET_LIBRARIES}
)
set_target_properties(physics_simulation PROPERTIES CXX_EXTENSIONS OFF)

add_executable(falling_spheres
    main.cpp
    tests/VisualTests.cpp
    research/Benchmark.cpp
    ui/MainWindow.cpp
    ui/RenderWidget.cpp
    ui/VideoEncoder.cpp
)
set_target_properties(falling_spheres PROPERTIES
    AUTOMOC ON
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)
target_link_libraries(falling_spheres PRIVATE Qt6::Widgets physics_simulation)
target_compile_definitions(falling_spheres PRIVATE
    BENCHMARK_BUILD_TYPE="$<CONFIG>"
    BENCHMARK_COMPILER="${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}"
)

if(MSVC)
    target_compile_options(falling_spheres PRIVATE /utf-8)
endif()
