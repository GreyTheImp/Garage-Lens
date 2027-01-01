cmake_minimum_required(VERSION 3.21)
project(GarageLensSnapshots LANGUAGES CXX)

if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Configure for Windows x64 (MSVC or LLVM-MinGW).")
endif()

add_library(GarageLens SHARED
    source/plugin.cpp
    source/near_hook.cpp
    source/hook_memory.cpp
    source/thread_suspend.cpp
    source/snapshots/main.cpp
    source/snapshots/host.cpp)
target_compile_features(GarageLens PRIVATE cxx_std_20)
target_compile_definitions(GarageLens PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE WINVER=0x0A00 _WIN32_WINNT=0x0A00)
target_include_directories(GarageLens PRIVATE source)
target_link_libraries(GarageLens PRIVATE user32 gdi32 gdiplus ole32)
set_target_properties(GarageLens PROPERTIES PREFIX "" SUFFIX ".asi")
if(MSVC)
    set_property(TARGET GarageLens PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    target_compile_options(GarageLens PRIVATE /W4 /utf-8 /EHsc)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(GarageLens PRIVATE -fms-extensions -mcx16)
    target_link_options(GarageLens PRIVATE -static)
endif()

add_executable(snapshot_selection_test tests/snapshot_selection.cpp)
target_compile_features(snapshot_selection_test PRIVATE cxx_std_20)
enable_testing()
add_test(NAME snapshot_selection COMMAND snapshot_selection_test)

add_executable(card_render_test tests/card_render.cpp)
target_compile_features(card_render_test PRIVATE cxx_std_20)
target_compile_definitions(card_render_test PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE WINVER=0x0A00 _WIN32_WINNT=0x0A00)
target_link_libraries(card_render_test PRIVATE user32 gdi32 gdiplus ole32)
add_test(NAME card_render COMMAND card_render_test "${CMAKE_CURRENT_SOURCE_DIR}/../plugins/GarageLens")
