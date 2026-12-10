
cmake_minimum_required(VERSION 3.24)

project(CS410-Project LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# -----------------------------
# External Dependencies
# -----------------------------

# libsodium is managed through vcpkg.
find_package(unofficial-sodium CONFIG REQUIRED)

# GoogleTest is downloaded and built through FetchContent.
include(FetchContent)

FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.16.0.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

FetchContent_MakeAvailable(googletest)

# -----------------------------
# Core Library
# -----------------------------

file(GLOB CORE_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)

list(REMOVE_ITEM CORE_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp"
)

add_library(core ${CORE_SOURCES})

target_include_directories(core PUBLIC include)

# Make libsodium available to anything linking against core.
target_link_libraries(core PUBLIC
    unofficial-sodium::sodium
)

# -----------------------------
# Application
# -----------------------------

add_executable(app src/main.cpp)

target_link_libraries(app PRIVATE core)

# -----------------------------
# GoogleTest
# -----------------------------

enable_testing()
include(GoogleTest)

add_custom_target(all_tests)

file(GLOB TEST_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_*.cpp"
)

foreach(test_src ${TEST_SOURCES})

    get_filename_component(name ${test_src} NAME_WE)
    string(REGEX REPLACE "^test_" "" name ${name})

    add_executable(${name}_tests ${test_src})

    target_link_libraries(${name}_tests PRIVATE
        core
        GTest::gtest_main
    )

    gtest_discover_tests(${name}_tests
        DISCOVERY_MODE PRE_TEST
    )

    add_dependencies(all_tests ${name}_tests)

endforeach()


#[[
-----------------------------
commands/notes
-----------------------------

Configure and build with vcpkg (below is all 1 line, this is so that the external library sodium is correctly linked to the project):

    cmake -S . -B build `
      -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake `
      -DVCPKG_TARGET_TRIPLET=x64-windows-static

Compile (Debug FOR MSVC, Will automatically build the tests as well):
     cmake --build build --config Debug

Run tests:
     ctest --test-dir build -C Debug --output-on-failure

Run program:
     build/Debug/app
     
Run with dummy accounts:
     build/Debug/app -u

]]