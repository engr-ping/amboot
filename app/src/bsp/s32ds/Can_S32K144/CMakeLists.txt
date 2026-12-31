# ---------------------------------------------------------------
#  S32K144 RTD driver library (S32DS board config; vendor RTD in src/hal/mcal)
#
#  Sources follow the S32DS project entries: RTD/src, generate/src, board.
#  Vendor code: built with -w (same rule as boot/CMakeLists.txt).
#
#  Include scope: this target must be created BEFORE the app's
#  include_directories()/add_definitions() in ../../../CMakeLists.txt, so it
#  does not inherit the app's include dirs.  The RTD/generate headers use
#  the same short names as the app (Platform.h, Platform_Cfg.h, CanIf_Cfg.h);
#  keeping the scopes separate prevents the app headers from being shadowed.
#
#  Expects from the parent scope:
#    AMBOOT_SDK_MCAL_DIR   SDK header root (boot/src/hal/mcal)
# ---------------------------------------------------------------

set(S32DS_CAN_DIR ${CMAKE_CURRENT_SOURCE_DIR})

file(GLOB S32DS_RTD_SOURCES      CONFIGURE_DEPENDS ${AMBOOT_APP_RTD_DIR}/src/*.c)
file(GLOB S32DS_GENERATE_SOURCES CONFIGURE_DEPENDS ${S32DS_CAN_DIR}/generate/src/*.c)
file(GLOB S32DS_BOARD_SOURCES    CONFIGURE_DEPENDS ${S32DS_CAN_DIR}/board/*.c)

# Platform.c defines Platform_Init(const Platform_ConfigType *), which clashes
# with the app's Platform_Init(void) in app/src/bsp/platform/Platform.c.  The static
# library only pulls in members that are referenced, so this is not linked
# unless a driver calls into it.

add_library(s32ds_can STATIC
    ${S32DS_RTD_SOURCES}
    ${S32DS_GENERATE_SOURCES}
    ${S32DS_BOARD_SOURCES}
)

# SDK module headers: same list as AMBOOT_RTD_INCLUDE_DIRS in boot/CMakeLists.txt
set(S32DS_SDK_INCLUDE_DIRS
    BaseNXP_TS_T40D2M30I0R0/header
    BaseNXP_TS_T40D2M30I0R0/include
    Platform_TS_T40D2M30I0R0/include
    Platform_TS_T40D2M30I0R0/startup/include
    Mcu_TS_T40D2M30I0R0/include
    Port_TS_T40D2M30I0R0/include
    CanIf_TS_T40D2M30I0R0/include
    Can_43_FLEXCAN_TS_T40D2M30I0R0/include
    Fls_TS_T40D2M30I0R0/include
    Det_TS_T40D2M30I0R0/include
    EcuM_TS_T40D2M30I0R0/include
    Dem_TS_T40D2M30I0R0/include
    Mcl_TS_T40D2M30I0R0/include
    Rte_TS_T40D2M30I0R0/include
    MemIf_TS_T40D2M30I0R0/include)
list(TRANSFORM S32DS_SDK_INCLUDE_DIRS PREPEND "${AMBOOT_SDK_MCAL_DIR}/")

target_include_directories(s32ds_can PRIVATE
    ${AMBOOT_APP_RTD_DIR}/include
    ${S32DS_CAN_DIR}/generate/include
    ${S32DS_CAN_DIR}/board
    ${S32DS_SDK_INCLUDE_DIRS}
)

target_compile_definitions(s32ds_can PRIVATE
    CPU_S32K144HFT0VLLT
    GCC
    ENABLE_FPU
    I_CACHE_ENABLE
    DISABLE_MCAL_INTERMODULE_ASR_CHECK
)

target_compile_options(s32ds_can PRIVATE -w)
