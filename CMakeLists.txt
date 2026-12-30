cmake_minimum_required(VERSION 3.16)
project(remarkable_widgets LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui)

# The extension itself is built by package.nix, against xochitl's Qt; this
# builds its core and its tests on a computer
add_library(core STATIC core/widgets.cpp core/pagefile.cpp core/remarkablewidgets.cpp core/remarkablewidgets.h)
target_include_directories(core PUBLIC core)
target_link_libraries(core PUBLIC Qt6::Core Qt6::Gui)

option(BUILD_TESTS "Build the tests" OFF)
if(BUILD_TESTS)
    enable_testing()
    add_executable(widgets_test tests/widgets_test.cpp)
    target_link_libraries(widgets_test core)
    target_compile_definitions(widgets_test PRIVATE TESTS_DATA="${CMAKE_CURRENT_SOURCE_DIR}/tests/data")
    add_test(NAME widgets COMMAND widgets_test)
    set_tests_properties(widgets PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
endif()
