cmake_minimum_required(VERSION 3.16)

project(FallingSpheres LANGUAGES CXX)

find_package(Qt6 REQUIRED COMPONENTS Widgets)

add_executable(falling_spheres
    main.cpp
    ui/MainWindow.cpp
    ui/RenderWidget.cpp
)
set_target_properties(falling_spheres PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)
target_link_libraries(falling_spheres PRIVATE Qt6::Widgets)

if(MSVC)
    target_compile_options(falling_spheres PRIVATE /utf-8)
endif()
