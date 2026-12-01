cmake_minimum_required(VERSION 3.20)
project(ReGenEngine VERSION 0.1.0 LANGUAGES CXX)

include(CTest)
find_package(Threads REQUIRED)

add_library(regen_core
    regen/core/src/version.cpp
    regen/core/src/entity_registry.cpp
)
target_include_directories(regen_core PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/regen/core/include>
)
target_compile_features(regen_core PUBLIC cxx_std_20)
target_link_libraries(regen_core PUBLIC Threads::Threads)

if(BUILD_TESTING)
    add_executable(regen_core_smoke tests/core/version_smoke.cpp)
    target_link_libraries(regen_core_smoke PRIVATE regen_core)
    add_test(NAME regen_core_smoke COMMAND regen_core_smoke)

    add_executable(regen_entity_registry_test tests/core/entity_registry.cpp)
    target_link_libraries(regen_entity_registry_test PRIVATE regen_core)
    add_test(NAME regen_entity_registry_test COMMAND regen_entity_registry_test)

    add_executable(regen_component_pool_test tests/core/component_pool.cpp)
    target_link_libraries(regen_component_pool_test PRIVATE regen_core)
    add_test(NAME regen_component_pool_test COMMAND regen_component_pool_test)

    add_executable(regen_world_test tests/core/world.cpp)
    target_link_libraries(regen_world_test PRIVATE regen_core)
    add_test(NAME regen_world_test COMMAND regen_world_test)

    add_executable(regen_job_scheduler_test tests/core/job_scheduler.cpp)
    target_link_libraries(regen_job_scheduler_test PRIVATE regen_core)
    add_test(NAME regen_job_scheduler_test COMMAND regen_job_scheduler_test)

    add_executable(regen_resource_manager_test tests/core/resource_manager.cpp)
    target_link_libraries(regen_resource_manager_test PRIVATE regen_core)
    add_test(NAME regen_resource_manager_test COMMAND regen_resource_manager_test)

    add_executable(regen_system_scheduler_test tests/core/system_scheduler.cpp)
    target_link_libraries(regen_system_scheduler_test PRIVATE regen_core)
    add_test(NAME regen_system_scheduler_test COMMAND regen_system_scheduler_test)
endif()
