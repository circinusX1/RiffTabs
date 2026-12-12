cmake_minimum_required(VERSION 3.20)

project(nnls-chroma LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(VAMP_SDK "C:/Users/marius/vamp-plugin-sdk")
add_library(nnls-chroma SHARED
    chromamethods.cpp
    NNLSBase.cpp
    NNLSChroma.cpp
    Chordino.cpp
    Tuning.cpp
    plugins.cpp
    nnls.c
    viterbi.cpp
)

#    "${VAMP_SDK}/src/vamp-sdk/PluginAdapter.cpp"
#     "${VAMP_SDK}/src/vamp-sdk/RealTime.cpp"


target_include_directories(nnls-chroma PRIVATE
    ${VAMP_SDK}
    "C:"
    "C:/vcpkg/installed/x64-windows-static/include"
    "C:/boost/boost_1_84_0"
)

target_link_libraries(nnls-chroma PRIVATE
    "C:/Users/marius/vamp-plugin-sdk/build/Desktop_x86_windows_msvc2026_pe_64bit_Release/vamp-sdk.lib"
    "C:/Users/marius/vamp-plugin-sdk/build/Desktop_x86_windows_msvc2026_pe_64bit_Release/vamp-hostsdk.lib"
)

# Enable M_PI and other math defines under MSVC
target_compile_definitions(nnls-chroma PRIVATE
    _USE_MATH_DEFINES
)

set_target_properties(nnls-chroma PROPERTIES
    PREFIX ""
    OUTPUT_NAME "nnls-chroma"
)
