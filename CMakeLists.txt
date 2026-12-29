cmake_minimum_required(VERSION 3.25)
project(ComposiaShadcn VERSION 0.1.4 LANGUAGES CXX)

option(COMPOSIA_SHADCN_GALLERY "Build the interactive control gallery" ${PROJECT_IS_TOP_LEVEL})
option(COMPOSIA_SHADCN_TESTS "Build renderer tests" ${PROJECT_IS_TOP_LEVEL})
option(COMPOSIA_SHADCN_INSTALL "Install the library and CMake package" ${PROJECT_IS_TOP_LEVEL})

if(PROJECT_IS_TOP_LEVEL AND NOT DEFINED CMAKE_MSVC_RUNTIME_LIBRARY)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
if(NOT TARGET Composia::Controls)
    include(cmake/Composia.cmake)
endif()

include(cmake/RequireComposia.cmake)
if(_shadcn_error)
    message(FATAL_ERROR "${_shadcn_error}")
endif()

include(GNUInstallDirs)
add_library(ComposiaShadcn STATIC
    src/Theme.cpp
    src/Motion.cpp
    src/Drawing.cpp
    src/Button.cpp
    src/Choice.cpp
    src/Range.cpp
    src/Progress.cpp
    src/TextBox.cpp
    src/List.cpp
    src/Picker.cpp
    src/Window.cpp
)
add_library(Composia::Shadcn ALIAS ComposiaShadcn)
set_target_properties(ComposiaShadcn PROPERTIES EXPORT_NAME Shadcn DEBUG_POSTFIX d)
target_compile_features(ComposiaShadcn PUBLIC cxx_std_23)
target_compile_options(ComposiaShadcn PRIVATE /W4)
target_include_directories(ComposiaShadcn PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_link_libraries(ComposiaShadcn PUBLIC Composia::Controls PRIVATE dxguid dwmapi)

if(COMPOSIA_SHADCN_GALLERY)
    add_executable(shadcn-gallery WIN32 gallery/main.cpp ${COMPOSIA_MANIFEST})
    target_link_libraries(shadcn-gallery PRIVATE Composia::Shadcn)
    target_compile_options(shadcn-gallery PRIVATE /W4 /utf-8)
endif()

if(COMPOSIA_SHADCN_TESTS)
    enable_testing()
    add_executable(shadcn-tests tests/main.cpp ${COMPOSIA_MANIFEST})
    target_link_libraries(shadcn-tests PRIVATE Composia::Shadcn)
    add_test(NAME shadcn COMMAND shadcn-tests)
    add_test(NAME shadcn-warp COMMAND shadcn-tests --warp)
    if(TARGET shadcn-gallery)
        add_test(NAME gallery COMMAND shadcn-gallery --smoke)
        add_test(NAME gallery-warp COMMAND shadcn-gallery --smoke-warp)
    endif()
    option(COMPOSIA_SHADCN_DESKTOP_TESTS "Run popup tests on an isolated desktop" OFF)
    if(COMPOSIA_SHADCN_DESKTOP_TESTS)
        add_test(NAME shadcn-popup COMMAND shadcn-tests --desktop)
        add_test(NAME shadcn-popup-warp COMMAND shadcn-tests --desktop-warp)
        set_tests_properties(shadcn-popup shadcn-popup-warp PROPERTIES LABELS desktop RUN_SERIAL TRUE TIMEOUT 30)
    endif()
endif()

if(COMPOSIA_SHADCN_INSTALL)
    include(CMakePackageConfigHelpers)
    include(cmake/SdkHeaders.cmake)
    _shadcn_sdk_headers(_shadcn_headers)
    if(NOT _shadcn_headers)
        message(FATAL_ERROR "Cannot locate Composia headers for the installed package.")
    endif()
    configure_file(cmake/ComposiaShadcnConfig.cmake.in ComposiaShadcnConfig.cmake @ONLY)

    set(package_dir "${CMAKE_INSTALL_LIBDIR}/cmake/ComposiaShadcn")
    install(TARGETS ComposiaShadcn EXPORT ComposiaShadcnTargets)
    install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
    install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/ComposiaShadcn)
    install(EXPORT ComposiaShadcnTargets NAMESPACE Composia:: DESTINATION ${package_dir})
    write_basic_package_version_file(ComposiaShadcnConfigVersion.cmake COMPATIBILITY SameMinorVersion)
    install(FILES cmake/RequireComposia.cmake cmake/SdkHeaders.cmake
        "${CMAKE_CURRENT_BINARY_DIR}/ComposiaShadcnConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/ComposiaShadcnConfigVersion.cmake" DESTINATION ${package_dir})
endif()
