cmake_minimum_required(VERSION 3.22)
project(OmaPDF VERSION 1.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS Widgets Gui Pdf PdfWidgets Svg Network PrintSupport Concurrent Test)
find_package(PkgConfig REQUIRED)
pkg_check_modules(QPDF REQUIRED IMPORTED_TARGET libqpdf)
pkg_check_modules(POPPLER_CPP REQUIRED IMPORTED_TARGET poppler-cpp)
pkg_check_modules(OPENCV REQUIRED opencv5)

# Arhitectură în stil omawrite/omacut: bibliotecă statică partajată între binar și teste
file(GLOB omapdf_sources CONFIGURE_DEPENDS src/*.cpp src/*.hpp)
list(REMOVE_ITEM omapdf_sources ${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp)

add_library(omapdf_core STATIC ${omapdf_sources})
target_include_directories(omapdf_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_include_directories(omapdf_core SYSTEM PUBLIC ${OPENCV_INCLUDE_DIRS})
target_compile_options(omapdf_core PUBLIC -Wall -Wextra -O2)
target_link_libraries(omapdf_core PUBLIC
    Qt6::Widgets
    Qt6::Gui
    Qt6::Pdf
    Qt6::PdfWidgets
    Qt6::Svg
    Qt6::Network
    Qt6::PrintSupport
    Qt6::Concurrent
    PkgConfig::QPDF
    PkgConfig::POPPLER_CPP
    opencv_photo
    opencv_imgproc
    opencv_core
)

add_executable(omapdf src/main.cpp)
target_link_libraries(omapdf PRIVATE omapdf_core)

enable_testing()
add_executable(omapdf_tests tests/omapdf_tests.cpp)
target_link_libraries(omapdf_tests PRIVATE omapdf_core Qt6::Test)
add_test(NAME omapdf_tests COMMAND omapdf_tests)
set_tests_properties(omapdf_tests PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QPA_PLATFORMTHEME=")
