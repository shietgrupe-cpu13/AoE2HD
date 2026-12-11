cmake_minimum_required(VERSION 3.22)
project(aoe2hd_recomp_core LANGUAGES C CXX)

add_library(recomp_graphics STATIC
    src/graphics/yv12.cpp
)
target_include_directories(recomp_graphics PUBLIC include)
target_compile_features(recomp_graphics PUBLIC cxx_std_17)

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
