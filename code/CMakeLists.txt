cmake_minimum_required(VERSION 3.21)
project(Scenograph LANGUAGES C CXX)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/utf-8 /W4)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Concurrent)
find_package(Threads REQUIRED)

add_library(scenograph_core STATIC src/scene.c src/render.c)
target_include_directories(scenograph_core PUBLIC src)
if(UNIX)
    target_link_libraries(scenograph_core PUBLIC m)
endif()

add_library(scenograph_frame STATIC src/frame.cpp)
target_link_libraries(scenograph_frame PUBLIC scenograph_core Qt6::Gui Threads::Threads)

add_library(scenograph_ui STATIC src/editor.cpp src/viewport.cpp src/viewport.hpp)
set_target_properties(scenograph_ui PROPERTIES AUTOMOC ON)
target_link_libraries(scenograph_ui PUBLIC scenograph_frame Qt6::Widgets Qt6::Concurrent)

qt_add_executable(scenograph src/main.cpp)
set_target_properties(scenograph PROPERTIES
    WIN32_EXECUTABLE ON
    MACOSX_BUNDLE ON
    MACOSX_BUNDLE_BUNDLE_NAME "Scenograph"
)
target_link_libraries(scenograph PRIVATE scenograph_ui)
install(TARGETS scenograph RUNTIME DESTINATION bin BUNDLE DESTINATION .)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 6.4 REQUIRED COMPONENTS Test)
    add_executable(scenograph_test tests/qt_port_test.cpp)
    set_target_properties(scenograph_test PROPERTIES AUTOMOC ON)
    target_link_libraries(scenograph_test PRIVATE scenograph_ui Qt6::Test)
    add_test(NAME scenograph_qt COMMAND scenograph_test)
    set_tests_properties(scenograph_qt PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()

option(SCENOGRAPH_BUILD_BENCHMARK "Build the course's Windows measurement driver" OFF)
if(SCENOGRAPH_BUILD_BENCHMARK AND WIN32)
    add_executable(scenograph-benchmark ../research/benchmark.cpp)
    target_compile_definitions(scenograph-benchmark PRIVATE
        NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS
        SCENOGRAPH_COMPILER="${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}"
    )
    target_link_libraries(scenograph-benchmark PRIVATE scenograph_frame)
endif()
