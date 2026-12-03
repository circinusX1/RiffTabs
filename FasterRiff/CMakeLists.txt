cmake_minimum_required(VERSION 3.16)
project(RiffTrain VERSION 2.5 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Multimedia)

qt_add_executable(RiffTrain
    main.cpp
    MainWindow.h
    MainWindow.cpp
    CustomWidgets.h
    CustomWidgets.cpp
    AudioSynthEngine.h
    AudioSynthEngine.cpp
    MusicTheory.h
    ScoreDocument.h
    ScoreDocument.cpp
    ScorePlayerWidget.h
    ScorePlayerWidget.cpp
    resources.qrc
)

target_link_libraries(RiffTrain PRIVATE Qt6::Widgets Qt6::Multimedia)
