cmake_minimum_required(VERSION 3.22)
project(aoe2hd_recomp_core LANGUAGES C CXX)

add_library(recomp_graphics STATIC
    src/graphics/yv12.cpp
)
target_include_directories(recomp_graphics PUBLIC include)
target_compile_features(recomp_graphics PUBLIC cxx_std_17)

include(CTest)
if(BUILD_TESTING)
    add_executable(yv12_fixture_test tests/yv12_fixture_test.cpp)
    target_link_libraries(yv12_fixture_test PRIVATE recomp_graphics)
    add_test(NAME yv12_fixture COMMAND yv12_fixture_test)

    add_executable(guest_memory_fixture_test tests/guest_memory_fixture_test.c)
    target_include_directories(guest_memory_fixture_test PRIVATE include)
    target_compile_features(guest_memory_fixture_test PRIVATE c_std_11)
    add_test(NAME guest_memory_fixture COMMAND guest_memory_fixture_test)
endif()
