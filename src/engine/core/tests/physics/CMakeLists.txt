cmake_minimum_required(VERSION 3.20)
project(physics_runtime_tests LANGUAGES CXX)
enable_testing()
if(NOT TARGET bone_layer_runtime)
    add_subdirectory("../bone_layers" bone-layers EXCLUDE_FROM_ALL)
endif()
set(ENGINE_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../..")
find_path(BULLET_INCLUDE_DIR btBulletDynamicsCommon.h REQUIRED)
if(TARGET BulletDynamics AND TARGET BulletCollision AND TARGET LinearMath)
    set(BULLET_DYNAMICS_LIBRARY BulletDynamics)
    set(BULLET_COLLISION_LIBRARY BulletCollision)
    set(BULLET_MATH_LIBRARY LinearMath)
else()
    find_library(BULLET_DYNAMICS_LIBRARY NAMES BulletDynamics_Debug BulletDynamics REQUIRED)
    find_library(BULLET_COLLISION_LIBRARY NAMES BulletCollision_Debug BulletCollision REQUIRED)
    find_library(BULLET_MATH_LIBRARY NAMES LinearMath_Debug LinearMath REQUIRED)
endif()
file(GLOB_RECURSE PHYSICS_SOURCES CONFIGURE_DEPENDS "${ENGINE_ROOT}/physics/src/*.cpp")
add_executable(physics_runtime_tests physics_runtime_tests.cpp bullet_converter_tests.cpp model_physics_tests.cpp ${PHYSICS_SOURCES}
    rigid_body_impulse_tests.cpp
    impulse_playback_tests.cpp
    physics_object_tests.cpp
    "${ENGINE_ROOT}/core/src/core/system/animation/model_event_impulse.cpp"
    "${ENGINE_ROOT}/engine_types/src/engine_types/input/model_click_settings.cpp"
    "${ENGINE_ROOT}/animation/src/animation/morph/impulse_morph.cpp"
    "${ENGINE_ROOT}/core/src/core/system/physics/impulse_morph_application.cpp"
    "${ENGINE_ROOT}/core/src/core/system/physics/physics_system.cpp")
target_compile_features(physics_runtime_tests PRIVATE cxx_std_23)
target_include_directories(physics_runtime_tests PRIVATE "${BULLET_INCLUDE_DIR}"
    "${ENGINE_ROOT}/physics/src")
target_link_libraries(physics_runtime_tests PRIVATE bone_layer_runtime
    "${BULLET_DYNAMICS_LIBRARY}" "${BULLET_COLLISION_LIBRARY}" "${BULLET_MATH_LIBRARY}")
if(MSVC)
    target_compile_options(physics_runtime_tests PRIVATE /utf-8 /W4)
endif()
add_test(NAME physics_runtime_tests COMMAND physics_runtime_tests)

include("${CMAKE_CURRENT_LIST_DIR}/../../../test_support/test_support.cmake")
target_link_libraries(physics_runtime_tests PRIVATE enishi_test_support)
