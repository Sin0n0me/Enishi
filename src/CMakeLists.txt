cmake_minimum_required (VERSION 3.24)
project(enishi_engine)
include("${CMAKE_CURRENT_SOURCE_DIR}/engine/cmake/CheckCxx23.cmake")
enishi_check_cxx23()

# MSVCコンパイラの場合のみ、ソースコードと実行バイナリの文字セットをUTF-8に設定
if(MSVC)
    add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:/utf-8>")
    add_compile_options("$<$<COMPILE_LANGUAGE:C>:/utf-8>")
    #add_compile_options("/GS")
    #add_compile_options("/fsanitize=address")
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
endif()

set(SOURCES
    "Application.h"
    "Application.cpp"
    "application/input/model_window_input.cpp"
    "application/input/model_window_input.h"
    "settings.h"
)
set(DEPEND_DIR ${CMAKE_CURRENT_SOURCE_DIR}/engine)

add_executable(${PROJECT_NAME} ${SOURCES})

if(WIN32)
    set_target_properties(${PROJECT_NAME} PROPERTIES
        WIN32_EXECUTABLE "$<CONFIG:Release>")
    if(MSVC OR CMAKE_CXX_SIMULATE_ID STREQUAL "MSVC")
        # GUIサブシステムでも既存のmainをCRTの初期化後に呼び出します。
        target_link_options(${PROJECT_NAME} PRIVATE "$<$<CONFIG:Release>:LINKER:/ENTRY:mainCRTStartup>")
    endif()
endif()

#
# フラグ設定
#
set(USE_SDL3 ON)
if(WIN32)
    option(USE_OPENGL40 "Use the OpenGL 4.0 renderer" OFF)
else()
    option(USE_OPENGL40 "Use the OpenGL 4.0 renderer" ON)
endif()

if(APPLE)
    option(USE_VULKAN "Use the Vulkan renderer" ON)
else()
    option(USE_VULKAN "Use the Vulkan renderer" OFF)
endif()
if(USE_VULKAN)
    set(USE_OPENGL40 OFF)
    set(USE_DIRECTX_11 OFF)
    find_package(Vulkan 1.3.216 REQUIRED COMPONENTS glslc)
elseif(USE_OPENGL40)
    set(USE_DIRECTX_11 OFF)
else()
    if(NOT WIN32)
        message(FATAL_ERROR "DirectX requires Windows. Enable USE_VULKAN or USE_OPENGL40 on Linux or macOS.")
    endif()
    set(USE_DIRECTX_11 ON)
endif()

#
# 以下依存設定
#
include(FetchContent)

FetchContent_Declare(EFFECT SOURCE_DIR ${DEPEND_DIR}/effect)
FetchContent_MakeAvailable(EFFECT)

FetchContent_Declare(
    CORE
    SOURCE_DIR ${DEPEND_DIR}/core
)
FetchContent_MakeAvailable(CORE)

FetchContent_Declare(
    SUB_SYSTEM
    SOURCE_DIR ${DEPEND_DIR}/sub_system
)
FetchContent_MakeAvailable(SUB_SYSTEM)

FetchContent_Declare(
    PLATFORM_IMPL
    SOURCE_DIR ${DEPEND_DIR}/platform_impl
)
FetchContent_MakeAvailable(PLATFORM_IMPL)

FetchContent_Declare(
    RENDERER
    SOURCE_DIR ${DEPEND_DIR}/renderer
)
FetchContent_MakeAvailable(RENDERER)

FetchContent_Declare(
    RENDER_PASS
    SOURCE_DIR ${DEPEND_DIR}/render_pass
)
FetchContent_MakeAvailable(RENDER_PASS)

FetchContent_MakeAvailable(RENDERER)

FetchContent_Declare(
    MODEL_CONTROLLER
    SOURCE_DIR ${DEPEND_DIR}/model_controller
)
FetchContent_MakeAvailable(MODEL_CONTROLLER)

FetchContent_Declare(
    PHYSICS
    SOURCE_DIR ${DEPEND_DIR}/physics
)
FetchContent_MakeAvailable(PHYSICS)

FetchContent_Declare(
    UI
    SOURCE_DIR ${DEPEND_DIR}/ui
)
FetchContent_MakeAvailable(UI)

FetchContent_Declare(
    SCRIPT
    SOURCE_DIR ${DEPEND_DIR}/script
)
FetchContent_MakeAvailable(SCRIPT)

set(DEPENDENCIES
    PRIVATE core
    PRIVATE platform
    PRIVATE sub_system
    PRIVATE platform_impl
    PRIVATE physics
    PRIVATE skinning_system
    PRIVATE model_controller
    PRIVATE renderer
    PRIVATE render_pass
    PRIVATE script
    PRIVATE bypass_shell
    PRIVATE ui
    PRIVATE engine_types
    PRIVATE enishi::debug
    PRIVATE foundation
    PRIVATE effect
)

#
# 以降は触らなくて良い
#

target_include_directories(${PROJECT_NAME} PUBLIC ./)

target_link_libraries(${PROJECT_NAME} ${DEPENDENCIES})
add_dependencies(${PROJECT_NAME} enishi-shell)

set(ENISHI_SHADER_RUNTIME_ROOT "${CMAKE_CURRENT_BINARY_DIR}/shader" CACHE STRING
    "Runtime shader root; use ./shader for a relocatable application package")

if(USE_DIRECTX_11)
    target_compile_definitions(${PROJECT_NAME} PRIVATE USE_DIRECTX_11)
    include("${CMAKE_CURRENT_SOURCE_DIR}/engine/cmake/CompileHLSL.cmake")
    enishi_compile_hlsl_shaders(enishi_hlsl_shaders "${CMAKE_CURRENT_SOURCE_DIR}/shader/hlsl"
        "${CMAKE_CURRENT_BINARY_DIR}/shader/directx")
    add_dependencies(${PROJECT_NAME} enishi_hlsl_shaders)
    target_compile_definitions(platform_impl PRIVATE
        ENISHI_GENERATED_SHADER_DIRECTORY="${ENISHI_SHADER_RUNTIME_ROOT}/directx")
endif()

if(USE_OPENGL40)
    target_compile_definitions(${PROJECT_NAME} PRIVATE USE_OPENGL40)
    include("${CMAKE_CURRENT_SOURCE_DIR}/engine/cmake/PrepareOpenGLShaders.cmake")
    enishi_prepare_opengl_shaders("${CMAKE_CURRENT_SOURCE_DIR}/shader/hlsl"
        "${CMAKE_CURRENT_BINARY_DIR}/shader/opengl")
    add_dependencies(${PROJECT_NAME} enishi_opengl_shaders)
    target_compile_definitions(platform_impl PRIVATE
        ENISHI_GENERATED_SHADER_DIRECTORY="${ENISHI_SHADER_RUNTIME_ROOT}/opengl")
    option(ENISHI_OPENGL_TESTS "Build asset-free OpenGL render-pass tests" OFF)
    if(ENISHI_OPENGL_TESTS)
        enable_testing()
        add_subdirectory(engine/renderer/tests/opengl)
    endif()
endif()

if(USE_VULKAN)
    include("${CMAKE_CURRENT_SOURCE_DIR}/engine/cmake/CompileVulkan.cmake")
    enishi_compile_vulkan_shaders(enishi_vulkan_shaders "${CMAKE_CURRENT_SOURCE_DIR}/shader/hlsl"
        "${CMAKE_CURRENT_BINARY_DIR}/shader/vulkan")
    add_dependencies(${PROJECT_NAME} enishi_vulkan_shaders)
    target_compile_definitions(platform_impl PRIVATE
        ENISHI_GENERATED_SHADER_DIRECTORY="${ENISHI_SHADER_RUNTIME_ROOT}/vulkan")
    option(ENISHI_VULKAN_TESTS "Build synthetic Vulkan rendering tests without model assets" OFF)
    if(ENISHI_VULKAN_TESTS)
        enable_testing()
        add_subdirectory(engine/renderer/tests/vulkan)
    endif()
endif()


option(ENISHI_SCRIPT_TESTS "Build asset-free script and UI validation" OFF)
if(ENISHI_SCRIPT_TESTS)
    enable_testing()
    add_subdirectory(engine/script/tests)
endif()

option(ENISHI_CURSOR_TESTS "Build asset-free procedural cursor pose validation" OFF)
if(ENISHI_CURSOR_TESTS)
    enable_testing()
    add_subdirectory(engine/animation/tests/procedural)
    add_subdirectory(engine/core/tests/cursor)
endif()

option(ENISHI_ECS_TESTS "Build asset-free ECS and error template validation" OFF)
if(ENISHI_ECS_TESTS)
    enable_testing()
    add_subdirectory(engine/ecs/tests)
endif()

set_target_properties(${PROJECT_NAME} PROPERTIES
    CXX_STANDARD 23
    CXX_STANDARD_REQUIRED ON
)

add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:SDL3::SDL3>
        $<TARGET_FILE_DIR:${PROJECT_NAME}>
)


# MSVCコンパイラのホットリロードを有効に
if (POLICY CMP0141)
  cmake_policy(SET CMP0141 NEW)
  set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<IF:$<AND:$<C_COMPILER_ID:MSVC>,$<CXX_COMPILER_ID:MSVC>>,$<$<CONFIG:Debug,RelWithDebInfo>:EditAndContinue>,$<$<CONFIG:Debug,RelWithDebInfo>:ProgramDatabase>>")
endif()

option(ENISHI_EFFECT_RENDER_TESTS "Build desktop crack overlay integration tests (requires a display)" OFF)
if(ENISHI_EFFECT_RENDER_TESTS)
    enable_testing()
    add_subdirectory(engine/effect/tests/render)
endif()

option(ENISHI_COMMON_TESTS "Build common model, animation and physics regression tests" OFF)
if(ENISHI_COMMON_TESTS)
    enable_testing()
    add_subdirectory(engine/tests)
endif()

option(ENISHI_RENDERER_RESOURCE_TESTS "Build asset-free resource interface tests" OFF)
if(ENISHI_RENDERER_RESOURCE_TESTS)
    enable_testing()
    add_subdirectory(engine/renderer/tests/resources)
endif()

option(COLLIDER_BUILD_TESTING "Build collider tests" OFF)
if(COLLIDER_BUILD_TESTING AND NOT ENISHI_COMMON_TESTS)
    enable_testing()
    add_subdirectory(engine/collider/tests)
endif()
