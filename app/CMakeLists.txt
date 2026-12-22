cmake_minimum_required(VERSION 3.28)

# ---------------------------------------------------------------
#  CanUdsPlatform — CAN communication stack with UDS diagnostics
#  Target: NXP S32K144 (ARM Cortex-M4F)
#  RTOS:   FreeRTOS
# ---------------------------------------------------------------
project(CanUdsPlatform C ASM)

# ---- Toolchain check ----
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Generic")
    message(FATAL_ERROR
        "This project requires cross-compilation.\n"
        "Use: cmake -DCMAKE_TOOLCHAIN_FILE=cmake/arm-none-eabi-s32k144.cmake ..\n"
        "Or run ./build.sh"
    )
endif()

# ---- FreeRTOS path (inside project) ----
set(FREERTOS_DIR "${CMAKE_SOURCE_DIR}/freertos")

# ---- aboot integration path ----
set(ABOOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../aboot")
if(NOT EXISTS "${ABOOT_DIR}/core/boot_manager.c")
    message(FATAL_ERROR
        "aboot sources not found at ${ABOOT_DIR}. "
        "Keep app/ and aboot/ as sibling directories in the repository."
    )
endif()

# ---- Compiler flags ----
set(CPU_FLAGS "-mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16")

set(CMAKE_C_FLAGS "${CPU_FLAGS} -std=c11 -Wall -Wextra -Wpedantic -ffunction-sections -fdata-sections --specs=nosys.specs -g")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wshadow -Wconversion -Wsign-conversion")

set(CMAKE_EXE_LINKER_FLAGS "${CPU_FLAGS} -Wl,--gc-sections -Wl,-Map=output.map -T${CMAKE_SOURCE_DIR}/platform/S32K144_App.ld")

# ---- Preprocessor definitions ----
add_definitions(
    -DUSE_FREERTOS
    -DAPP_START_ADDR=0x0000C000
    -DABOOT_PLATFORM_S32K144
)

# ---- Include directories ----
include_directories(
    app
    canif
    com
    config
    include
    osal
    platform
    uds
    vhal
    drivers/cmsis
    ${ABOOT_DIR}/include
    ${ABOOT_DIR}
    ${FREERTOS_DIR}/include
    ${FREERTOS_DIR}/portable/GCC/ARM_CM4F
)

# ---- FreeRTOS sources ----
set(FREERTOS_SOURCES
    ${FREERTOS_DIR}/source/tasks.c
    ${FREERTOS_DIR}/source/queue.c
    ${FREERTOS_DIR}/source/list.c
    ${FREERTOS_DIR}/source/timers.c
    ${FREERTOS_DIR}/source/event_groups.c
    ${FREERTOS_DIR}/source/stream_buffer.c
    ${FREERTOS_DIR}/portable/GCC/ARM_CM4F/port.c
    ${FREERTOS_DIR}/portable/MemMang/heap_4.c
)

# ---- Project sources ----
set(PROJECT_SOURCES
    # Application
    app/App_Main.c
    app/App_Diag.c

    # CAN Interface
    canif/CanIf.c

    # COM
    com/Com.c

    # Platform (includes startup assembly + FlexCAN driver)
    platform/Platform.c
    platform/S32K144_CanDrv.c
    platform/startup_S32K144.s

    # UDS
    uds/Uds.c
    uds/Uds_Session.c
    uds/Uds_Reset.c
    uds/Uds_Rdbi.c
    uds/Uds_Routine.c
    uds/Uds_TesterPresent.c

    # VHAL — S32K144_CanDrv.c provides the hardware implementation
    # (replaces the software-only Vhal_Can.c for cross-compilation)

    # OSAL — FreeRTOS adaptation layer
    osal/Osal_FreeRTOS.c

    # aboot shared BootManager/App integration (from sibling aboot/)
    ${ABOOT_DIR}/core/boot_manager.c
    ${ABOOT_DIR}/core/aboot_app.c
    ${ABOOT_DIR}/pal/s32k144/hal_system_s32k144.c
)

# ---- Executable ----
add_executable(output.elf ${PROJECT_SOURCES} ${FREERTOS_SOURCES})

# Ensure output is named output.elf (no suffix addition)

# ---- Post-build: generate hex + bin + size report ----
add_custom_command(TARGET output.elf POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O ihex   output.elf output.hex
    COMMAND ${CMAKE_OBJCOPY} -O binary --gap-fill 0xFF output.elf output.bin
    COMMAND ${CMAKE_SIZE} output.elf
    COMMENT "Generating HEX and BIN files"
)
