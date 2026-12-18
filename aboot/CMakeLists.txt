cmake_minimum_required(VERSION 3.16)
project(aboot C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

include(CTest)

option(ABOOT_BUILD_TESTS "Build host simulation tests with the host C compiler" ON)
option(ABOOT_BUILD_ARM "Build S32K144 PBL/SBL/App images with arm-none-eabi-gcc" ON)
# Optional cache overrides:
#   -DABOOT_ARM_GCC=/path/to/arm-none-eabi-gcc
#   -DABOOT_ARM_OBJCOPY=/path/to/arm-none-eabi-objcopy

set(ABOOT_INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/pal/sim
    ${CMAKE_CURRENT_SOURCE_DIR}/tests
)

set(ABOOT_HOST_CORE_PBL_SRCS
    core/aboot_app.c
    core/app_table.c
    core/boot_jump.c
    core/boot_main.c
    core/boot_manager.c
    core/boot_persist.c
    core/crc32.c
    core/flash_engine.c
    core/sbl_loader.c
)
set(ABOOT_HOST_CORE_SBL_SRCS
    core/boot_main.c
    core/boot_manager.c
    core/boot_persist.c
    core/crc32.c
    core/flash_engine.c
)
set(ABOOT_HOST_PROTO_SRCS
    protocol/boot_protocol.c
    protocol/flash_service.c
    protocol/isotp.c
    protocol/uds_server.c
)
set(ABOOT_HOST_SIM_SRCS
    pal/common/hal_crc_sw.c
    pal/sim/hal_clock_sim.c
    pal/sim/hal_comm_sim.c
    pal/sim/hal_flash_sim.c
    pal/sim/hal_irq_sim.c
    pal/sim/hal_memory_sim.c
    pal/sim/hal_system_sim.c
    pal/sim/hal_time_sim.c
    pal/sim/hal_wdog_sim.c
    pal/sim/sim_board.c
)

# ---------------------------------------------------------------------------
# Host simulation tests (default: host gcc/cc + CTest)
# ---------------------------------------------------------------------------
if(ABOOT_BUILD_TESTS)
    enable_testing()

    add_library(aboot_host_pbl STATIC
        ${ABOOT_HOST_CORE_PBL_SRCS}
        ${ABOOT_HOST_PROTO_SRCS}
        ${ABOOT_HOST_SIM_SRCS}
        sbl/boot_table.c
    )
    target_include_directories(aboot_host_pbl PUBLIC ${ABOOT_INCLUDE_DIRS})
    target_compile_definitions(aboot_host_pbl PUBLIC ABOOT_PLATFORM_SIM)
    target_compile_options(aboot_host_pbl PRIVATE -Wall -Wextra -Werror)

    add_library(aboot_host_sbl STATIC
        ${ABOOT_HOST_CORE_SBL_SRCS}
        ${ABOOT_HOST_PROTO_SRCS}
        ${ABOOT_HOST_SIM_SRCS}
        sbl/boot_table.c
    )
    target_include_directories(aboot_host_sbl PUBLIC ${ABOOT_INCLUDE_DIRS})
    target_compile_definitions(aboot_host_sbl PUBLIC
        ABOOT_PLATFORM_SIM
        ABOOT_TARGET_SBL
    )
    target_compile_options(aboot_host_sbl PRIVATE -Wall -Wextra -Werror)

    add_library(aboot_host_persist STATIC
        ${ABOOT_HOST_CORE_PBL_SRCS}
        ${ABOOT_HOST_PROTO_SRCS}
        ${ABOOT_HOST_SIM_SRCS}
        sbl/boot_table.c
    )
    target_include_directories(aboot_host_persist PUBLIC ${ABOOT_INCLUDE_DIRS})
    target_compile_definitions(aboot_host_persist PUBLIC
        ABOOT_PLATFORM_SIM
        ABOOT_PERSIST_ENABLED=1
    )
    target_compile_options(aboot_host_persist PRIVATE -Wall -Wextra -Werror)

    function(aboot_add_host_test test_name test_source test_lib)
        add_executable(${test_name} tests/${test_source})
        target_link_libraries(${test_name} PRIVATE ${test_lib})
        target_include_directories(${test_name} PRIVATE ${ABOOT_INCLUDE_DIRS})
        target_compile_options(${test_name} PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ${test_name} COMMAND ${test_name})
    endfunction()

    aboot_add_host_test(test_crc32 test_crc32.c aboot_host_pbl)
    aboot_add_host_test(test_boot_manager test_boot_manager.c aboot_host_pbl)
    aboot_add_host_test(test_app_table test_app_table.c aboot_host_pbl)
    aboot_add_host_test(test_boot_table test_boot_table.c aboot_host_pbl)
    aboot_add_host_test(test_boot_flow test_boot_flow.c aboot_host_pbl)
    aboot_add_host_test(test_flash_engine test_flash_engine.c aboot_host_pbl)
    aboot_add_host_test(test_sbl_loader test_sbl_loader.c aboot_host_pbl)
    aboot_add_host_test(test_isotp test_isotp.c aboot_host_pbl)
    aboot_add_host_test(test_uds_pbl test_uds_pbl.c aboot_host_pbl)
    aboot_add_host_test(test_boot_persist test_boot_persist.c aboot_host_persist)
    aboot_add_host_test(test_uds_sbl test_uds_sbl.c aboot_host_sbl)
endif()

# ---------------------------------------------------------------------------
# Optional S32K144 cross build (arm-none-eabi-gcc, GNU ld scripts)
# ---------------------------------------------------------------------------
if(ABOOT_BUILD_ARM)
    if(NOT ABOOT_ARM_GCC)
        find_program(ABOOT_ARM_GCC NAMES arm-none-eabi-gcc)
    endif()
    if(NOT ABOOT_ARM_OBJCOPY)
        find_program(ABOOT_ARM_OBJCOPY NAMES arm-none-eabi-objcopy)
    endif()

    if(ABOOT_ARM_GCC AND ABOOT_ARM_OBJCOPY)
        set(ABOOT_ARM_DIR ${CMAKE_CURRENT_BINARY_DIR}/arm)
        file(MAKE_DIRECTORY ${ABOOT_ARM_DIR})

        set(ABOOT_ARM_CFLAGS
            -mcpu=cortex-m4
            -mthumb
            -mfloat-abi=soft
            -std=c99
            -Os
            -Wall
            -Wextra
            -Werror
            -ffreestanding
            -fno-builtin
            -fdata-sections
            -ffunction-sections
            -DABOOT_PLATFORM_S32K144
            -Iinclude
            -I.
        )

        set(ABOOT_ARM_PROTO_SRCS
            protocol/boot_protocol.c
            protocol/flash_service.c
            protocol/isotp.c
            protocol/uds_server.c
        )
        set(ABOOT_ARM_PAL_SRCS
            pal/common/hal_crc_sw.c
            pal/s32k144/hal_clock_s32k144.c
            pal/s32k144/hal_comm_s32k144.c
            pal/s32k144/hal_flash_s32k144.c
            pal/s32k144/hal_irq_s32k144.c
            pal/s32k144/hal_memory_s32k144.c
            pal/s32k144/hal_pinmux_s32k144.c
            pal/s32k144/hal_system_s32k144.c
            pal/s32k144/hal_time_s32k144.c
            pal/s32k144/hal_wdog_s32k144.c
        )
        set(ABOOT_ARM_PBL_SRCS
            core/app_table.c
            core/boot_jump.c
            core/boot_main.c
            core/boot_manager.c
            core/boot_persist.c
            core/crc32.c
            core/sbl_loader.c
            ${ABOOT_ARM_PROTO_SRCS}
            ${ABOOT_ARM_PAL_SRCS}
        )
        set(ABOOT_ARM_SBL_SRCS
            sbl/boot_table.c
            sbl/sbl_main.c
            core/boot_main.c
            core/boot_manager.c
            core/boot_persist.c
            core/crc32.c
            core/flash_engine.c
            ${ABOOT_ARM_PROTO_SRCS}
            ${ABOOT_ARM_PAL_SRCS}
        )
        set(ABOOT_ARM_APP_SRCS
            examples/app/app_example.c
            core/aboot_app.c
            core/boot_manager.c
            pal/s32k144/hal_system_s32k144.c
        )

        add_custom_command(
            OUTPUT ${ABOOT_ARM_DIR}/aboot-pbl.elf
                   ${ABOOT_ARM_DIR}/aboot-pbl.bin
            COMMAND ${CMAKE_COMMAND} -E make_directory ${ABOOT_ARM_DIR}
            COMMAND ${ABOOT_ARM_GCC} ${ABOOT_ARM_CFLAGS}
                    -T pbl/s32k144_pbl.ld -nostdlib
                    -Wl,--gc-sections
                    -Wl,-Map=${ABOOT_ARM_DIR}/aboot-pbl.map
                    pbl/startup_s32k144.S ${ABOOT_ARM_PBL_SRCS}
                    -lgcc -o ${ABOOT_ARM_DIR}/aboot-pbl.elf
            COMMAND ${ABOOT_ARM_OBJCOPY} -O binary
                    ${ABOOT_ARM_DIR}/aboot-pbl.elf
                    ${ABOOT_ARM_DIR}/aboot-pbl.bin
            DEPENDS pbl/startup_s32k144.S pbl/s32k144_pbl.ld
                    ${ABOOT_ARM_PBL_SRCS}
            WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
            VERBATIM
        )
        add_custom_target(arm-pbl
            DEPENDS ${ABOOT_ARM_DIR}/aboot-pbl.elf
                    ${ABOOT_ARM_DIR}/aboot-pbl.bin
        )

        add_custom_command(
            OUTPUT ${ABOOT_ARM_DIR}/aboot-sbl.elf
                   ${ABOOT_ARM_DIR}/aboot-sbl.bin
            COMMAND ${CMAKE_COMMAND} -E make_directory ${ABOOT_ARM_DIR}
            COMMAND ${ABOOT_ARM_GCC} ${ABOOT_ARM_CFLAGS}
                    -DABOOT_TARGET_SBL
                    -T sbl/s32k144_sbl.ld -nostdlib
                    -Wl,--gc-sections
                    -Wl,-Map=${ABOOT_ARM_DIR}/aboot-sbl.map
                    sbl/startup_s32k144.S ${ABOOT_ARM_SBL_SRCS}
                    -lgcc -o ${ABOOT_ARM_DIR}/aboot-sbl.elf
            COMMAND ${ABOOT_ARM_OBJCOPY} -O binary
                    ${ABOOT_ARM_DIR}/aboot-sbl.elf
                    ${ABOOT_ARM_DIR}/aboot-sbl.bin
            DEPENDS sbl/startup_s32k144.S sbl/s32k144_sbl.ld
                    ${ABOOT_ARM_SBL_SRCS}
            WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
            VERBATIM
        )
        add_custom_target(arm-sbl
            DEPENDS ${ABOOT_ARM_DIR}/aboot-sbl.elf
                    ${ABOOT_ARM_DIR}/aboot-sbl.bin
        )

        add_custom_command(
            OUTPUT ${ABOOT_ARM_DIR}/app-example.elf
                   ${ABOOT_ARM_DIR}/app-example.bin
            COMMAND ${CMAKE_COMMAND} -E make_directory ${ABOOT_ARM_DIR}
            COMMAND ${ABOOT_ARM_GCC} ${ABOOT_ARM_CFLAGS}
                    -T examples/app/s32k144_app.ld -nostdlib
                    -Wl,--gc-sections
                    -Wl,-Map=${ABOOT_ARM_DIR}/app-example.map
                    examples/app/startup_s32k144.S ${ABOOT_ARM_APP_SRCS}
                    -lgcc -o ${ABOOT_ARM_DIR}/app-example.elf
            COMMAND ${ABOOT_ARM_OBJCOPY} -O binary
                    ${ABOOT_ARM_DIR}/app-example.elf
                    ${ABOOT_ARM_DIR}/app-example.bin
            DEPENDS examples/app/startup_s32k144.S
                    examples/app/s32k144_app.ld
                    ${ABOOT_ARM_APP_SRCS}
            WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
            VERBATIM
        )
        add_custom_target(arm-app
            DEPENDS ${ABOOT_ARM_DIR}/app-example.elf
                    ${ABOOT_ARM_DIR}/app-example.bin
        )
    else()
        message(STATUS "arm-none-eabi-gcc/objcopy not found; ARM targets disabled")
    endif()
endif()
