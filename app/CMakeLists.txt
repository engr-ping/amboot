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

# ---- amboot (auto mcu bootloader) integration path ----
set(AMBOOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../boot")
set(AMBOOT_COMMON_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../common")
if(NOT EXISTS "${AMBOOT_COMMON_DIR}/core/boot_manager.c")
    message(FATAL_ERROR
        "amboot sources not found at ${AMBOOT_DIR}. "
        "Keep app/, boot/ and common/ as sibling directories in the repository."
    )
endif()

# Build the PBL with its own flags/linker script, not the APP's hard-float ABI.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(AMBOOT_BUILD_TESTS OFF)
set(AMBOOT_BUILD_ARM ON)
set(AMBOOT_PBL_ONLY ON)
set(AMBOOT_ARM_GCC "${CMAKE_C_COMPILER}")
set(AMBOOT_ARM_OBJCOPY "${CMAKE_OBJCOPY}")
add_subdirectory("${AMBOOT_DIR}" boot EXCLUDE_FROM_ALL)
set(PBL_BIN "${CMAKE_CURRENT_BINARY_DIR}/boot/arm/amboot-pbl.bin")
set(PBL_ARRAY "${CMAKE_CURRENT_BINARY_DIR}/generated/pbl_image")
add_custom_command(
    OUTPUT "${PBL_ARRAY}.c" "${PBL_ARRAY}.h"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/generated"
    COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/scripts/bin2c.py"
            "${PBL_BIN}" "${PBL_ARRAY}.c" "${PBL_ARRAY}.h" pbl_image
    DEPENDS arm-pbl "${PBL_BIN}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/bin2c.py"
    VERBATIM)

# ---- Compiler flags ----
set(CPU_FLAGS "-mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16")

set(CMAKE_C_FLAGS "${CPU_FLAGS} -std=c11 -Wall -Wextra -Wpedantic -ffunction-sections -fdata-sections --specs=nosys.specs -g")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wshadow -Wconversion -Wsign-conversion")

set(CMAKE_EXE_LINKER_FLAGS "${CPU_FLAGS} -Wl,--gc-sections -Wl,-Map=output.map -T${CMAKE_SOURCE_DIR}/platform/S32K144_App.ld")

# ---- S32K144 RTD driver library (synced from boot/hal/s32ds/Can_S32K144) ----
# Must be added BEFORE add_definitions()/include_directories() below so the
# library keeps its own include scope (see drivers/s32ds/Can_S32K144/CMakeLists.txt).
set(AMBOOT_SDK_MCAL_DIR "${AMBOOT_DIR}/hal/mcal")
add_subdirectory(drivers/s32ds/Can_S32K144)
set(AMBOOT_MCAL "${AMBOOT_DIR}/hal/pal/s32k144/mcal")
target_sources(s32ds_can PRIVATE
    ${AMBOOT_SDK_MCAL_DIR}/CanIf_TS_T40D2M30I0R0/src/CanIf.c
    ${AMBOOT_SDK_MCAL_DIR}/Platform_TS_T40D2M30I0R0/startup/src/system.c
    ${AMBOOT_SDK_MCAL_DIR}/Port_TS_T40D2M30I0R0/src/Port_Ci_Port_Ip.c
    ${AMBOOT_SDK_MCAL_DIR}/Rte_TS_T40D2M30I0R0/src/SchM_Port.c
    ${AMBOOT_MCAL}/hal_clock_mcal.c
    ${AMBOOT_MCAL}/hal_pinmux_mcal.c
    ${AMBOOT_MCAL}/hal_comm_mcal.c
    ${AMBOOT_MCAL}/hal_wdog_mcal.c)
target_include_directories(s32ds_can PRIVATE ${AMBOOT_DIR} ${AMBOOT_DIR}/common/include)
target_compile_definitions(s32ds_can PRIVATE AMBOOT_PLATFORM_S32K144 AMBOOT_CLOCK_MCAL_PLL48)

# ---- Preprocessor definitions ----
add_definitions(
    -DUSE_FREERTOS
    -DAPP_START_ADDR=0x0000C000
    -DAMBOOT_PLATFORM_S32K144
    -DAMBOOT_CLOCK_MCAL_PLL48
    -DAMBOOT_APP_POLLING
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
    ${AMBOOT_COMMON_DIR}/include
    ${AMBOOT_DIR}/common/include
    ${AMBOOT_DIR}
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
    app/App_Led.c

    # The polling image uses RTD CanIf/FlexCAN, not the PC simulation stack.
    platform/Platform.c
    platform/startup_S32K144.s

    # UDS
    uds/Uds.c
    uds/Uds_Session.c
    uds/Uds_Reset.c
    uds/Uds_Rdbi.c
    uds/Uds_Routine.c
    uds/Uds_TesterPresent.c

    # OSAL — FreeRTOS adaptation layer
    osal/Osal_FreeRTOS.c

    # amboot (auto mcu bootloader) shared BootManager/App integration (from sibling common/)
    ${AMBOOT_COMMON_DIR}/core/boot_manager.c
    ${AMBOOT_COMMON_DIR}/core/amboot_app.c
    ${AMBOOT_DIR}/hal/pal/s32k144/mcal/hal_system_mcal.c
)

# ---- Executable ----
# App_Led.c uses the Dio RTD API, which needs the RTD/generate headers. Those
# directories contain CanIf.h/Platform.h/*_Cfg.h that would shadow app headers,
# so they are added only to this translation unit.
set(S32DS_CAN_SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/drivers/s32ds/Can_S32K144)
set_source_files_properties(app/App_Main.c ${AMBOOT_DIR}/hal/pal/s32k144/mcal/hal_system_mcal.c PROPERTIES
    INCLUDE_DIRECTORIES "${AMBOOT_SDK_MCAL_DIR}/BaseNXP_TS_T40D2M30I0R0/header")
set_source_files_properties(app/App_Led.c PROPERTIES
    INCLUDE_DIRECTORIES "${AMBOOT_SDK_MCAL_DIR}/BaseNXP_TS_T40D2M30I0R0/header;${AMBOOT_SDK_MCAL_DIR}/BaseNXP_TS_T40D2M30I0R0/include;${AMBOOT_SDK_MCAL_DIR}/Platform_TS_T40D2M30I0R0/startup/include;${S32DS_CAN_SRC_DIR}/RTD/include;${S32DS_CAN_SRC_DIR}/generate/include")
add_executable(output.elf ${PROJECT_SOURCES} ${FREERTOS_SOURCES} "${PBL_ARRAY}.c")
target_link_libraries(output.elf PRIVATE s32ds_can)
set_property(TARGET output.elf APPEND PROPERTY LINK_DEPENDS "${CMAKE_SOURCE_DIR}/platform/S32K144_App.ld")

# Only the debugger image may preinstall the APP0 validity phrase.
set(JTAG_IMAGE "JTAG/PBL_APP")
set(APP_IMAGE "PBL/APP")
set(APP_ONLY --remove-section=.bootloader --remove-section=.app_validity)
set(FLASH_FILES "${JTAG_IMAGE}.hex" "${JTAG_IMAGE}.bin" "${APP_IMAGE}.bin" "${APP_IMAGE}.s19")
add_custom_command(
    OUTPUT ${FLASH_FILES}
    COMMAND ${CMAKE_COMMAND} -E make_directory JTAG PBL
    # Omit the ELF's APP debug entry point; hardware reset uses the PBL vectors.
    COMMAND ${CMAKE_OBJCOPY} -O ihex --set-start=0 $<TARGET_FILE:output.elf> "${JTAG_IMAGE}.hex"
    COMMAND ${CMAKE_OBJCOPY} -O binary --gap-fill 0xFF $<TARGET_FILE:output.elf> "${JTAG_IMAGE}.bin"
    COMMAND ${CMAKE_OBJCOPY} ${APP_ONLY} -O binary --gap-fill 0xFF $<TARGET_FILE:output.elf> "${APP_IMAGE}.bin"
    COMMAND ${CMAKE_OBJCOPY} ${APP_ONLY} -O srec --srec-forceS3 $<TARGET_FILE:output.elf> "${APP_IMAGE}.s19"
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:output.elf>
    DEPENDS output.elf
    COMMENT "Generating JTAG (PBL + APP0) and PBL (APP0 only) images"
    VERBATIM)
add_custom_target(flash-images ALL DEPENDS ${FLASH_FILES})
