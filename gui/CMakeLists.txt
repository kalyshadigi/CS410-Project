cmake_minimum_required(VERSION 3.24)

# Standalone GUI build. Configure this folder directly (cmake -S gui ...);
# it compiles the project's existing core from ../src and ../include without
# modifying anything outside gui/. See gui/README.md.
project(LibraryGUI LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# vcpkg "*-static" triplets (e.g. x64-windows-static) use the static MSVC runtime;
# the executable has to match or MSVC fails with LNK2038 runtime mismatches.
if(MSVC AND VCPKG_TARGET_TRIPLET MATCHES "-static$")
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

get_filename_component(LIBRARY_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)

if(NOT EXISTS "${LIBRARY_ROOT}/include/Library.h")
    message(FATAL_ERROR "gui/ must sit inside the CS410 project root (expected ${LIBRARY_ROOT}/include/Library.h)")
endif()

# Dependencies come from gui/vcpkg.json (manifest mode)
find_package(unofficial-sodium CONFIG REQUIRED)
find_package(glfw3 CONFIG REQUIRED)
find_package(imgui CONFIG REQUIRED)
find_package(OpenGL REQUIRED)

# Same core sources the CLI uses, minus its main()
file(GLOB CORE_SOURCES CONFIGURE_DEPENDS "${LIBRARY_ROOT}/src/*.cpp")
list(REMOVE_ITEM CORE_SOURCES "${LIBRARY_ROOT}/src/main.cpp")

add_executable(library_gui main.cpp ${CORE_SOURCES})

target_include_directories(library_gui PRIVATE "${LIBRARY_ROOT}/include")

target_link_libraries(library_gui PRIVATE
    unofficial-sodium::sodium
    imgui::imgui
    glfw
    OpenGL::GL
)

# Lets the app find data/ when launched from anywhere
target_compile_definitions(library_gui PRIVATE LIBRARY_PROJECT_ROOT="${LIBRARY_ROOT}")

if(APPLE)
    target_compile_definitions(library_gui PRIVATE GL_SILENCE_DEPRECATION)
endif()

if(WIN32)
    # PasswordUtils.h includes <windows.h>; stop it defining min/max macros
    target_compile_definitions(library_gui PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

if(MSVC)
    target_compile_options(library_gui PRIVATE /utf-8)
endif()
