cmake_minimum_required(VERSION 3.16)
project(GuitarNoteDetector LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Multimedia OpenGLWidgets)

qt_add_executable(GuitarNoteDetector
    main.cpp
    .gitignore
)

target_link_libraries(GuitarNoteDetector PRIVATE
    Qt6::Widgets
    Qt6::Multimedia
    Qt6::OpenGLWidgets
)

# Post-build step: create a 'bin' directory in the source root and copy the executable there
add_custom_command(TARGET GuitarNoteDetector POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_SOURCE_DIR}/bin"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "$<TARGET_FILE:GuitarNoteDetector>"
        "${CMAKE_SOURCE_DIR}/bin/$<TARGET_FILE_NAME:GuitarNoteDetector>"
    COMMENT "Deploying GuitarNoteDetector executable to ${CMAKE_SOURCE_DIR}/bin"
)
