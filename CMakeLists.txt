cmake_minimum_required(VERSION 3.20)
project(ReGenEngine VERSION 0.1.0 LANGUAGES CXX)

include(CTest)

add_library(regen_core
    regen/core/src/version.cpp
)
target_include_directories(regen_core PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/regen/core/include>
)
target_compile_features(regen_core PUBLIC cxx_std_20)

if(BUILD_TESTING)
    add_executable(regen_core_smoke tests/core/version_smoke.cpp)
    target_link_libraries(regen_core_smoke PRIVATE regen_core)
    add_test(NAME regen_core_smoke COMMAND regen_core_smoke)
endif()
