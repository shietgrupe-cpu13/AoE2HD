cmake_minimum_required(VERSION 3.22)
project(aoe2hd_recomp_core LANGUAGES C CXX)

# MojoShader is pinned to the reviewed commit whose GLSL ES 3 profile was
# exercised against the private shader corpus. Keep its source in the build
# tree: its CMake configuration generates mojoshader_version.h in-source.
include(FetchContent)
set(BUILD_SHARED_LIBS OFF)
set(PROFILE_D3D OFF)
set(PROFILE_BYTECODE OFF)
set(PROFILE_HLSL OFF)
set(PROFILE_GLSL120 OFF)
set(PROFILE_GLSLES ON)
set(PROFILE_GLSLES3 ON)
set(PROFILE_GLSL ON)
set(PROFILE_ARB1 OFF)
set(PROFILE_ARB1_NV OFF)
set(PROFILE_METAL OFF)
set(PROFILE_SPIRV OFF)
set(PROFILE_GLSPIRV OFF)
set(EFFECT_SUPPORT OFF)
FetchContent_Declare(mojoshader
    GIT_REPOSITORY https://github.com/icculus/mojoshader.git
    GIT_TAG d4b40d87737d770fd62f256f9e718a65d223504f
    GIT_SHALLOW FALSE
)
FetchContent_MakeAvailable(mojoshader)

add_library(recomp_graphics STATIC
    src/graphics/yv12.cpp
    src/graphics/shader_translate.cpp
    src/graphics/d3dx9_math.c
)
target_include_directories(recomp_graphics PUBLIC include)
target_include_directories(recomp_graphics PRIVATE ${mojoshader_SOURCE_DIR})
target_compile_features(recomp_graphics PUBLIC cxx_std_17)
target_compile_features(recomp_graphics PRIVATE c_std_11)
target_link_libraries(recomp_graphics PRIVATE mojoshader)

if(UNIX)
    add_library(guest_address_space STATIC src/recomp/guest_address_space.c)
    target_include_directories(guest_address_space PUBLIC include)
    target_compile_features(guest_address_space PUBLIC c_std_11)

    add_library(lan_discovery STATIC src/network/lan_discovery.cpp)
    target_include_directories(lan_discovery PUBLIC include)
    target_compile_features(lan_discovery PUBLIC cxx_std_17)
endif()

include(CTest)
option(ENABLE_RUNTIME_FIXTURES "Use pinned runtime and Mesa on the host" OFF)
if(ANDROID)
    add_custom_target(export_core
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/export"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:guest_address_space> $<TARGET_FILE:lan_discovery> $<TARGET_FILE:recomp_graphics>
            $<TARGET_FILE:mojoshader> "${CMAKE_BINARY_DIR}/export/"
        DEPENDS guest_address_space lan_discovery recomp_graphics mojoshader)
endif()
if(BUILD_TESTING)
    if(ENABLE_RUNTIME_FIXTURES)
        set(runtime "${CMAKE_CURRENT_SOURCE_DIR}/upstream/recomp/runtime")
        # The decoder only needs an opaque window type on the host.
        file(WRITE "${CMAKE_BINARY_DIR}/host/android/native_window.h"
             "typedef struct ANativeWindow ANativeWindow;\n")
        add_executable(texture_upload_test tests/texture_upload_test.c
            src/graphics/texture_upload.c "${runtime}/d3d9_formats.c")
        target_link_libraries(texture_upload_test PRIVATE EGL GLESv2)
        add_executable(win32_extra_test tests/win32_extra_test.c src/recomp/win32_extra.c)
        foreach(fixture IN ITEMS texture_upload_test win32_extra_test)
            target_include_directories(${fixture} PRIVATE include "${runtime}" "${CMAKE_BINARY_DIR}/host")
            target_compile_options(${fixture} PRIVATE -UNDEBUG -fsanitize=undefined -fno-sanitize-recover=all)
            target_link_options(${fixture} PRIVATE -fsanitize=undefined)
            add_test(NAME ${fixture} COMMAND ${fixture})
        endforeach()
        set_tests_properties(texture_upload_test PROPERTIES ENVIRONMENT
            "EGL_PLATFORM=surfaceless;LIBGL_ALWAYS_SOFTWARE=1")
        set_tests_properties(win32_extra_test PROPERTIES ENVIRONMENT "TZ=Asia/Shanghai")
    endif()
    add_executable(yv12_fixture_test tests/yv12_fixture_test.cpp)
    target_link_libraries(yv12_fixture_test PRIVATE recomp_graphics)
    add_test(NAME yv12_fixture COMMAND yv12_fixture_test)

    add_executable(shader_translation_fixture_test tests/shader_translation_fixture_test.cpp)
    target_link_libraries(shader_translation_fixture_test PRIVATE recomp_graphics)
    add_test(NAME shader_translation_fixture COMMAND shader_translation_fixture_test)

    add_executable(d3dx9_math_fixture_test tests/d3dx9_math_fixture_test.c)
    target_link_libraries(d3dx9_math_fixture_test PRIVATE recomp_graphics)
    target_compile_features(d3dx9_math_fixture_test PRIVATE c_std_11)
    target_compile_options(d3dx9_math_fixture_test PRIVATE -UNDEBUG)
    add_test(NAME d3dx9_math_fixture COMMAND d3dx9_math_fixture_test)

    if(UNIX)
        add_executable(lan_discovery_test tests/lan_discovery_test.cpp)
        target_link_libraries(lan_discovery_test PRIVATE lan_discovery)
        target_compile_options(lan_discovery_test PRIVATE -UNDEBUG)
        add_test(NAME lan_discovery_codec COMMAND lan_discovery_test)
    endif()

    add_executable(guest_memory_fixture_test tests/guest_memory_fixture_test.c)
    target_include_directories(guest_memory_fixture_test PRIVATE include)
    target_compile_features(guest_memory_fixture_test PRIVATE c_std_11)
    add_test(NAME guest_memory_fixture COMMAND guest_memory_fixture_test)

    if(UNIX)
        add_executable(guest_address_space_test tests/guest_address_space_test.c)
        target_link_libraries(guest_address_space_test PRIVATE guest_address_space)
        target_include_directories(guest_address_space_test PRIVATE include)
        target_compile_features(guest_address_space_test PRIVATE c_std_11)
        add_test(NAME guest_address_space COMMAND guest_address_space_test)
    endif()
endif()
