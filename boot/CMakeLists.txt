cmake_minimum_required(VERSION 3.16)
project(uds_bootloader C ASM)

# ── Chip selection ──
set(CHIP "SIM" CACHE STRING "Target MCU: STM32 | TC3XX | S32G | S32K144 | SIM")
set_property(CACHE CHIP PROPERTY STRINGS STM32 TC3XX S32G S32K144 SIM)

# ── Bus selection ──
set(BUS "CANFD" CACHE STRING "Bus type: CAN | CANFD")
set_property(CACHE BUS PROPERTY STRINGS CAN CANFD)

message(STATUS "Target CHIP: ${CHIP}")
message(STATUS "Target BUS:  ${BUS}")

# ── Compile definitions ──
add_compile_definitions(CHIP_${CHIP})
add_compile_definitions(BUS_${BUS})

if(BUS STREQUAL "CANFD")
    add_compile_definitions(CANFD_ENABLED=1)
else()
    add_compile_definitions(CANFD_ENABLED=0)
endif()

# ── Common sources ──
set(COMMON_SOURCES
    config/bootloader_config.h
    config/flash_layout.h
    hal/hal_can.c
    hal/hal_flash.c
    hal/hal_timer.c
    hal/hal_system.c
    hal/hal_memory.c
    core/boot_manager.c
    core/flash_engine.c
    core/crc.c
    uds/iso15765.c
    uds/uds_services.c
    uds/uds_server.c
    app/main.c
)

# ── Chip-specific HAL sources ──
if(CHIP STREQUAL "SIM")
    list(APPEND COMMON_SOURCES
        ports/sim/hal_can.c
        ports/sim/hal_flash.c
        ports/sim/hal_timer.c
    )
elseif(CHIP STREQUAL "STM32")
    list(APPEND COMMON_SOURCES
        ports/stm32/hal_can.c
        ports/stm32/hal_flash.c
        ports/stm32/hal_timer.c
    )
elseif(CHIP STREQUAL "TC3XX")
    list(APPEND COMMON_SOURCES
        ports/tc3xx/hal_can.c
        ports/tc3xx/hal_flash.c
        ports/tc3xx/hal_timer.c
    )
elseif(CHIP STREQUAL "S32G")
    list(APPEND COMMON_SOURCES
        ports/s32g/hal_can.c
        ports/s32g/hal_flash.c
        ports/s32g/hal_timer.c
    )
elseif(CHIP STREQUAL "S32K144")
    list(APPEND COMMON_SOURCES
        ports/S32K144/hal_can.c
        ports/S32K144/hal_flash.c
        ports/S32K144/hal_timer.c
        ports/S32K144/hal_system.c
        ports/S32K144/hal_memory.c
        ports/S32K144/startup_S32K144.s
        ports/S32K144/flash_config_S32K144.s
    )
endif()

# ── Executable ──
add_executable(${PROJECT_NAME} ${COMMON_SOURCES})

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

# ── Compiler flags ──
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(${PROJECT_NAME} PRIVATE
        -std=c99
        -Wall
        -Wextra
        -Wpedantic
        $<$<CONFIG:Debug>:-g -O0>
        $<$<CONFIG:Release>:-Os>
    )
endif()

# ── SIM platform needs POSIX features ──
if(CHIP STREQUAL "SIM")
    add_compile_definitions(_GNU_SOURCE)
    target_link_libraries(${PROJECT_NAME} PRIVATE rt)
endif()

# ── Link flags for embedded targets (not SIM) ──
if(NOT CHIP STREQUAL "SIM")
    target_link_options(${PROJECT_NAME} PRIVATE
        -nostartfiles
        -Wl,--gc-sections
        -T${CMAKE_CURRENT_SOURCE_DIR}/ports/${CHIP}/linker_${CHIP}.ld
    )
endif()
