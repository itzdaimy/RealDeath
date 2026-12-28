cmake_minimum_required(VERSION 3.24)
project(RealDeath VERSION 0.5.0 LANGUAGES CXX)

if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "RealDeath requires Windows x64. Configure Visual Studio with -A x64.")
endif()

set(REALDEATH_GAME_BUILD "1.0.2.1")
option(REALDEATH_DEV "Build with the test menu on F6" OFF)
set(REALDEATH_OUTPUT "${PROJECT_SOURCE_DIR}/bin")
if(NOT REALDEATH_DEV)
    string(APPEND REALDEATH_OUTPUT "/release")
endif()

include(FetchContent)
set(VISE_SDK_ARCHIVE
    "https://github.com/letilav0/VISE/releases/download/v1.2.0/VISE-Developer-SDK-1.2.0-windows-x64.zip"
    CACHE STRING "Release URL or absolute path to the VISE Developer SDK zip")
FetchContent_Declare(vise_sdk
    URL "${VISE_SDK_ARCHIVE}"
    URL_HASH SHA256=3012b12467edd214e2f364666c58e95b865465a9568be8c29500e524f540a318
)
FetchContent_MakeAvailable(vise_sdk)
find_package(VISE 0.1.0 EXACT CONFIG REQUIRED PATHS "${vise_sdk_SOURCE_DIR}" NO_DEFAULT_PATH)

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

file(GLOB_RECURSE REALDEATH_SOURCES CONFIGURE_DEPENDS src/*.cpp)
list(REMOVE_ITEM REALDEATH_SOURCES "${PROJECT_SOURCE_DIR}/src/plugin.cpp")
if(NOT REALDEATH_DEV)
    list(FILTER REALDEATH_SOURCES EXCLUDE REGEX "/src/trials/")
endif()
add_library(rescue STATIC ${REALDEATH_SOURCES})
target_include_directories(rescue PUBLIC src)
target_compile_definitions(rescue PUBLIC WIN32_LEAN_AND_MEAN NOMINMAX REALDEATH_DEV=$<BOOL:${REALDEATH_DEV}>)
target_link_libraries(rescue PUBLIC vise::sdk_cpp xinput)
if(MSVC)
    target_compile_options(rescue PUBLIC /W4 /permissive- /utf-8 /MP)
endif()

add_library(RealDeath MODULE src/plugin.cpp)
target_link_libraries(RealDeath PRIVATE rescue)
target_compile_definitions(RealDeath PRIVATE REALDEATH_VERSION="${PROJECT_VERSION}"
    REALDEATH_GAME_BUILD="${REALDEATH_GAME_BUILD}")
set_target_properties(RealDeath PROPERTIES
    PREFIX ""
    SUFFIX ".asi"
    LIBRARY_OUTPUT_DIRECTORY "$<1:${REALDEATH_OUTPUT}>"
)

include(CTest)
if(BUILD_TESTING)
    add_test(NAME loads COMMAND "${vise_sdk_SOURCE_DIR}/bin/vise-sdk-host.exe" "$<TARGET_FILE:RealDeath>")

    add_executable(rescue_test tests/rescue.cpp)
    target_link_libraries(rescue_test PRIVATE rescue)
    add_test(NAME rescue COMMAND rescue_test)
endif()
