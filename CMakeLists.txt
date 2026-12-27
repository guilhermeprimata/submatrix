cmake_minimum_required(VERSION 3.20)
project(submatrix C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(SMX_BUILD_TESTS "Build unit tests" ON)
option(SMX_BUILD_TOOLS "Build offline verification & acoustic calibration tool" ON)
option(SMX_ENABLE_SANITIZERS "Enable ASan + UBSan (Linux GCC/Clang)" OFF)

if (CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra -Werror)
    if (SMX_ENABLE_SANITIZERS)
        add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
        add_link_options(-fsanitize=address,undefined)
    endif()
endif()

set(SMX_CORE_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/core/smx_wavetables.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/core/smx_synth.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/core/smx_seq.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/core/smx_arp.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/core/smx_fx.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/core/smx_presets.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/core/smx_storage.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/core/smx_gfx_reason.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/core/smx_ui.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/core/smx_engine.c"
)

add_library(smx_core STATIC ${SMX_CORE_SOURCES})
target_include_directories(smx_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/core/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/hal"
)
if (UNIX)
    target_link_libraries(smx_core PUBLIC m)
endif()

add_library(smx_hal_test STATIC
    "${CMAKE_CURRENT_SOURCE_DIR}/platform/test/smx_hal_test.c"
)
target_include_directories(smx_hal_test PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/hal"
    "${CMAKE_CURRENT_SOURCE_DIR}/core/include"
)

if (SMX_BUILD_TESTS)
    enable_testing()
    function(smx_add_test name src)
        add_executable(${name} "${CMAKE_CURRENT_SOURCE_DIR}/${src}")
        target_link_libraries(${name} PRIVATE smx_core smx_hal_test)
        if (UNIX AND NOT APPLE)
            target_link_libraries(${name} PRIVATE m)
        endif()
        add_test(NAME ${name} COMMAND ${name})
    endfunction()

    smx_add_test(test_smx_dsp_synth  tests/unit/test_smx_dsp_synth.c)
    smx_add_test(test_smx_seq_stack  tests/unit/test_smx_seq_stack.c)
    smx_add_test(test_smx_perf_audio tests/unit/test_smx_perf_audio.c)
endif()

if (SMX_BUILD_TOOLS)
    add_executable(smx_verify "${CMAKE_CURRENT_SOURCE_DIR}/tools/smx_verify.c")
    target_link_libraries(smx_verify PRIVATE smx_core smx_hal_test)
    if (UNIX AND NOT APPLE)
        target_link_libraries(smx_verify PRIVATE m)
    endif()
    set_target_properties(smx_verify PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tools")
endif()
