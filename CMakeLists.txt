cmake_minimum_required(VERSION 3.25)
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" OWP_VERSION LIMIT_COUNT 1)
project(OpenWeatherPlace VERSION "${OWP_VERSION}" LANGUAGES CXX)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION")
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
    add_compile_options(/utf-8 /W4 /permissive- /EHsc)
    add_compile_definitions(NOMINMAX _CRT_SECURE_NO_WARNINGS)
    if(VCPKG_TARGET_TRIPLET MATCHES "-static$")
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
else()
    add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:-Wall;-Wextra;-Wpedantic;-Wconversion;-Wshadow;-Wformat=2>")
endif()

find_package(cpr 1.15.1 CONFIG REQUIRED)
find_package(nlohmann_json 3.12.0 CONFIG REQUIRED)

add_library(owp STATIC
    src/Application.cpp
    src/Forecast.cpp
    src/Local.cpp
    src/Store.cpp
    src/Validation.cpp
    src/Weather.cpp
    src/WeatherClient.cpp
)
target_include_directories(owp PUBLIC include)
target_link_libraries(owp PUBLIC nlohmann_json::nlohmann_json PRIVATE cpr::cpr)
target_compile_definitions(owp PUBLIC OWP_VERSION="${PROJECT_VERSION}")

add_executable(weather main.cpp)
target_link_libraries(weather PRIVATE owp)
if(MSVC)
    target_sources(weather PRIVATE resources/weather.manifest)
elseif(MINGW)
    enable_language(RC)
    target_sources(weather PRIVATE resources/weather.rc)
    target_include_directories(weather PRIVATE resources)
    set_property(SOURCE resources/weather.rc APPEND PROPERTY OBJECT_DEPENDS
                 "${CMAKE_CURRENT_SOURCE_DIR}/resources/weather.manifest")
endif()
install(TARGETS weather RUNTIME DESTINATION bin)

include(CTest)
if(BUILD_TESTING)
    add_executable(owp_tests tests/Test.cpp)
    target_link_libraries(owp_tests PRIVATE owp)
    add_test(NAME offline_suite COMMAND owp_tests)
    add_test(NAME cli_version COMMAND weather --version)
    set_tests_properties(cli_version PROPERTIES PASS_REGULAR_EXPRESSION "${PROJECT_VERSION}")
    add_test(NAME cli_help COMMAND weather --help)
    add_test(NAME cli_utf8 COMMAND "${CMAKE_COMMAND}"
        "-DPROGRAM=$<TARGET_FILE:weather>" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/Cli.cmake")
endif()
