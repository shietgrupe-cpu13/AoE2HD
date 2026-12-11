cmake_minimum_required(VERSION 3.22)
project(aoe2hd_recomp_core LANGUAGES C CXX)

# MojoShader is pinned to the reviewed commit whose GLSL ES 3 profile was
# exercised against the private shader corpus. Keep its source in the build
# tree: its CMake configuration generates mojoshader_version.h in-source.
include(FetchContent)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(PROFILE_D3D OFF CACHE BOOL "" FORCE)
set(PROFILE_BYTECODE OFF CACHE BOOL "" FORCE)
set(PROFILE_HLSL OFF CACHE BOOL "" FORCE)
set(PROFILE_GLSL120 OFF CACHE BOOL "" FORCE)
set(PROFILE_GLSLES ON CACHE BOOL "" FORCE)
set(PROFILE_GLSLES3 ON CACHE BOOL "" FORCE)
set(PROFILE_GLSL OFF CACHE BOOL "" FORCE)
set(PROFILE_ARB1 OFF CACHE BOOL "" FORCE)
set(PROFILE_ARB1_NV OFF CACHE BOOL "" FORCE)
set(PROFILE_METAL OFF CACHE BOOL "" FORCE)
set(PROFILE_SPIRV OFF CACHE BOOL "" FORCE)
set(PROFILE_GLSPIRV OFF CACHE BOOL "" FORCE)
set(EFFECT_SUPPORT OFF CACHE BOOL "" FORCE)
FetchContent_Declare(mojoshader
    GIT_REPOSITORY https://github.com/icculus/mojoshader.git
    GIT_TAG d4b40d87737d770fd62f256f9e718a65d223504f
    GIT_SHALLOW FALSE
)
FetchContent_MakeAvailable(mojoshader)

add_library(recomp_graphics STATIC
    src/graphics/yv12.cpp
    src/graphics/shader_translate.cpp
)
target_include_directories(recomp_graphics PUBLIC include)
target_compile_features(recomp_graphics PUBLIC cxx_std_17)
target_link_libraries(recomp_graphics PRIVATE mojoshader)

if(UNIX)
    add_library(guest_address_space STATIC src/recomp/guest_address_space.c)
    target_include_directories(guest_address_space PUBLIC include)
    target_compile_features(guest_address_space PUBLIC c_std_11)
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(yv12_fixture_test tests/yv12_fixture_test.cpp)
    target_link_libraries(yv12_fixture_test PRIVATE recomp_graphics)
    add_test(NAME yv12_fixture COMMAND yv12_fixture_test)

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
