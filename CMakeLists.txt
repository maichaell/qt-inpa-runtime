cmake_minimum_required(VERSION 3.16)
project(INPAQtRuntime VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC OFF)

# Find Qt6 or Qt5
find_package(Qt6 COMPONENTS Widgets Core Gui)
if(NOT Qt6_FOUND)
    find_package(Qt5 5.15 REQUIRED COMPONENTS Widgets Core Gui)
    set(QT_VERSION_MAJOR 5)
else()
    set(QT_VERSION_MAJOR 6)
endif()

# Source files
set(SOURCES
    src/main.cpp
    src/mainwindow.cpp
    src/screen_widget.cpp
    src/ipo_types.cpp
    src/ipo_parser.cpp
    src/ipo_dumper.cpp
    src/execution_context.cpp
    src/ui_provider.cpp
    src/vm.cpp
    src/screen_executor.cpp
    src/main_scheduler.cpp
    src/inpa_widget.cpp
)

set(HEADERS
    include/mainwindow.h
    include/screen_widget.h
    include/ipo_types.h
    include/ipo_parser.h
    include/ipo_dumper.h
    include/execution_context.h
    include/ui_provider.h
    include/vm.h
    include/screen_executor.h
    include/main_scheduler.h
    include/inpa_widget.h
)

# Executable
add_executable(${PROJECT_NAME} ${SOURCES} ${HEADERS})

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(${PROJECT_NAME} PRIVATE
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Gui
)

# Platform-specific settings
if(WIN32)
    set_property(TARGET ${PROJECT_NAME} PROPERTY WIN32_EXECUTABLE FALSE)
endif()

# Install
install(TARGETS ${PROJECT_NAME}
    RUNTIME DESTINATION bin
)

# Tests (optional)
option(BUILD_TESTS "Build tests" OFF)
if(BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
