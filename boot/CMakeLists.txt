cmake_minimum_required(VERSION 3.20)
project(amboot C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

include(CTest)

option(AMBOOT_BUILD_TESTS "Build host simulation tests with the host C compiler" ON)
option(AMBOOT_BUILD_ARM "Build S32K144 PBL/SBL images with arm-none-eabi-gcc" ON)
# TEST BUILD ONLY: skip UDS SecurityAccess in the PBL (bench testing without a
# seed/key exchange).  Leave OFF for any image that leaves the lab.
option(AMBOOT_SKIP_SECURITY_TEST "TEST ONLY: skip the UDS security gate in the PBL" OFF)
# Optional cache overrides:
#   -DAMBOOT_ARM_GCC=/path/to/arm-none-eabi-gcc
#   -DAMBOOT_ARM_OBJCOPY=/path/to/arm-none-eabi-objcopy

# ---------------------------------------------------------------------------
# Single source manifest (shared with the S32DS project generator)
# ---------------------------------------------------------------------------
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/sources.json" AMBOOT_MANIFEST)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/sources.json")

# amboot_json_list(<out> <key> [<key> ...]): read a JSON string array into a CMake list.
function(amboot_json_list out_var)
    string(JSON _arr GET "${AMBOOT_MANIFEST}" ${ARGN})
    string(JSON _n LENGTH "${_arr}")
    set(_out "")
    if(_n GREATER 0)
        math(EXPR _last "${_n} - 1")
        foreach(_i RANGE 0 ${_last})
            string(JSON _item GET "${_arr}" ${_i})
            list(APPEND _out "${_item}")
        endforeach()
    endif()
    set(${out_var} "${_out}" PARENT_SCOPE)
endfunction()

# amboot_json_string(<out> <key> [<key> ...]): read a JSON string value.
function(amboot_json_string out_var)
    string(JSON _v GET "${AMBOOT_MANIFEST}" ${ARGN})
    set(${out_var} "${_v}" PARENT_SCOPE)
endfunction()

amboot_json_list(HOST_PBL_CORE    host pbl_core)
amboot_json_list(HOST_PROTO       host proto)
amboot_json_list(HOST_SBL_CORE    host sbl_core)
amboot_json_list(HOST_SBL_PERSIST host sbl_persist)
amboot_json_list(HOST_APP_SHARED host app_shared)
amboot_json_list(HOST_SIM         host sim)

amboot_json_list(ARM_PBL_CORE    arm pbl_core)
amboot_json_list(ARM_PBL_PROTO   arm pbl_proto)
amboot_json_list(ARM_PBL_MCAL    arm pbl_mcal)
amboot_json_list(ARM_PBL_RTD     arm pbl_rtd)
amboot_json_list(ARM_PBL_CONFIG  arm pbl_config)
amboot_json_list(ARM_SBL_CORE    arm sbl_core)
amboot_json_list(ARM_SBL_MCAL    arm sbl_mcal)
amboot_json_list(ARM_SBL_RTD     arm sbl_rtd)
amboot_json_list(ARM_SBL_CONFIG  arm sbl_config)
amboot_json_string(ARM_RTD_ROOT arm rtd_root)
amboot_json_string(ARM_PBL_STARTUP arm pbl_startup)
amboot_json_string(ARM_PBL_LD      arm pbl_ld)
amboot_json_string(ARM_SBL_LD      arm sbl_ld)

# Include roots.  Each image only sees the headers it needs:
#   src/bsp/include    platform configuration and shared boot headers
#   src/app/include    PBL-private application-layer headers
#   src/svc/include    service-layer headers (protocol, BootTable, CRC32)
#   src/drv/include    driver-layer headers (Flash engine, SBL API, persistence)
#   src                include root for hal/*, svc/protocol/* and other layer paths
set(AMBOOT_INC_BSP      ${CMAKE_CURRENT_SOURCE_DIR}/src/bsp/include)
set(AMBOOT_INC_APP      ${CMAKE_CURRENT_SOURCE_DIR}/src/app/include)
set(AMBOOT_INC_SVC      ${CMAKE_CURRENT_SOURCE_DIR}/src/svc/include)
set(AMBOOT_INC_DRV      ${CMAKE_CURRENT_SOURCE_DIR}/src/drv/include)
set(AMBOOT_INC_ROOT     ${CMAKE_CURRENT_SOURCE_DIR}/src)
set(AMBOOT_INCLUDE_DIRS
    ${AMBOOT_INC_BSP} ${AMBOOT_INC_APP}
    ${AMBOOT_INC_SVC} ${AMBOOT_INC_DRV}
    ${AMBOOT_INC_ROOT}
    ${CMAKE_CURRENT_SOURCE_DIR}/tests
)

# ---------------------------------------------------------------------------
# Host simulation tests (default: host gcc/cc + CTest)
# ---------------------------------------------------------------------------
if(AMBOOT_BUILD_TESTS)
    enable_testing()

    add_library(amboot_host_pbl STATIC
        ${HOST_PBL_CORE} ${HOST_PROTO} ${HOST_APP_SHARED} ${HOST_SIM}
    )
    target_include_directories(amboot_host_pbl PUBLIC
        ${AMBOOT_INC_BSP} ${AMBOOT_INC_APP}
        ${AMBOOT_INC_SVC} ${AMBOOT_INC_DRV} ${AMBOOT_INC_ROOT})
    target_compile_definitions(amboot_host_pbl PUBLIC AMBOOT_PLATFORM_SIM)
    target_compile_options(amboot_host_pbl PRIVATE -Wall -Wextra -Werror)

    add_library(amboot_host_sbl STATIC
        ${HOST_SBL_CORE} ${HOST_SIM}
    )
    target_include_directories(amboot_host_sbl PUBLIC
        ${AMBOOT_INC_BSP} ${AMBOOT_INC_APP}
        ${AMBOOT_INC_SVC} ${AMBOOT_INC_DRV} ${AMBOOT_INC_ROOT})
    target_compile_definitions(amboot_host_sbl PUBLIC AMBOOT_PLATFORM_SIM)
    target_compile_options(amboot_host_sbl PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(amboot_host_pbl PRIVATE amboot_host_sbl)

    add_library(amboot_host_persist STATIC
        ${HOST_PBL_CORE} ${HOST_APP_SHARED} ${HOST_SBL_PERSIST} ${HOST_SIM}
    )
    target_include_directories(amboot_host_persist PUBLIC
        ${AMBOOT_INC_BSP} ${AMBOOT_INC_APP}
        ${AMBOOT_INC_SVC} ${AMBOOT_INC_DRV} ${AMBOOT_INC_ROOT})
    target_compile_definitions(amboot_host_persist PUBLIC
        AMBOOT_PLATFORM_SIM
        AMBOOT_PERSIST_ENABLED=1
    )
    target_compile_options(amboot_host_persist PRIVATE -Wall -Wextra -Werror)

    function(amboot_add_host_test test_name test_source)
        add_executable(${test_name} tests/${test_source})
        target_link_libraries(${test_name} PRIVATE ${ARGN})
        target_include_directories(${test_name} PRIVATE ${AMBOOT_INCLUDE_DIRS})
        target_compile_options(${test_name} PRIVATE -Wall -Wextra -Werror)
        add_test(NAME ${test_name} COMMAND ${test_name})
    endfunction()

    amboot_add_host_test(test_crc32 test_crc32.c amboot_host_pbl)
    amboot_add_host_test(test_boot_manager test_boot_manager.c amboot_host_pbl)
    amboot_add_host_test(test_app_table test_app_table.c amboot_host_pbl)
    amboot_add_host_test(test_boot_table test_boot_table.c amboot_host_sbl)
    amboot_add_host_test(test_boot_flow test_boot_flow.c amboot_host_pbl)
    amboot_add_host_test(test_flash_engine test_flash_engine.c amboot_host_sbl amboot_host_pbl)
    amboot_add_host_test(test_sbl_loader test_sbl_loader.c amboot_host_pbl)
    amboot_add_host_test(test_isotp test_isotp.c amboot_host_pbl)
    amboot_add_host_test(test_can_raw test_can_raw.c amboot_host_pbl)
    amboot_add_host_test(test_uds_pbl test_uds_pbl.c amboot_host_pbl)
    set(_app ${CMAKE_CURRENT_SOURCE_DIR}/../app)
    target_sources(test_uds_pbl PRIVATE
        src/svc/protocol/boot_protocol.c
        ${_app}/src/svc/uds/Uds.c ${_app}/src/svc/uds/Uds_Session.c ${_app}/src/svc/uds/Uds_Reset.c
        ${_app}/src/svc/uds/Uds_Rdbi.c ${_app}/src/svc/uds/Uds_Routine.c ${_app}/src/svc/uds/Uds_TesterPresent.c)
    target_include_directories(test_uds_pbl PRIVATE
        ${_app}/src/svc/uds ${_app}/src/bsp/platform ${_app}/src/bsp/config
        ${_app}/src/svc/config ${_app}/src/drv/config ${_app}/src/svc/canif
        ${_app}/src/drv/vhal ${_app}/src/os/osal)
    target_compile_definitions(test_uds_pbl PRIVATE AMBOOT_APP_POLLING)
    amboot_add_host_test(test_boot_persist test_boot_persist.c amboot_host_persist)
endif()

# ---------------------------------------------------------------------------
# Optional S32K144 cross build (arm-none-eabi-gcc, GNU ld scripts)
#
# Every .c / .S file is compiled to its own object by a custom command, then
# the image is linked from those objects.  Two source classes:
#   amboot (auto mcu bootloader)   - this repository: -Wall -Wextra -Werror
#   vendor  - RTD sources and the generated/board configuration: -w
# RTD headers are on -isystem; the S32K144 generate/board configuration and
# the amboot (auto mcu bootloader) headers are on -I.  The RTD tree location is the cache variable
#   AMBOOT_S32K1_RTD   (override with -DAMBOOT_S32K1_RTD=<path>)
# ---------------------------------------------------------------------------
if(AMBOOT_BUILD_ARM)
    if(NOT AMBOOT_ARM_GCC)
        find_program(AMBOOT_ARM_GCC NAMES arm-none-eabi-gcc)
    endif()
    if(NOT AMBOOT_ARM_OBJCOPY)
        find_program(AMBOOT_ARM_OBJCOPY NAMES arm-none-eabi-objcopy)
    endif()

    if(AMBOOT_ARM_GCC AND AMBOOT_ARM_OBJCOPY)
        set(AMBOOT_S32K1_RTD "${CMAKE_CURRENT_SOURCE_DIR}/${ARM_RTD_ROOT}" CACHE PATH
            "RTD module root (repo copy of the used SDK files, hal/mcal)")

        set(AMBOOT_ARM_DIR ${CMAKE_CURRENT_BINARY_DIR}/arm)
        file(MAKE_DIRECTORY ${AMBOOT_ARM_DIR})
        set(AMBOOT_ARM_ARCH_FLAGS -mcpu=cortex-m4 -mthumb -mfloat-abi=soft)
        set(AMBOOT_ARM_CODE_FLAGS
            -std=c99 -Os -g -ffreestanding -fno-builtin
            -fdata-sections -ffunction-sections)
        set(AMBOOT_ARM_AMBOOT_WARN_FLAGS -Wall -Wextra -Werror)
        set(AMBOOT_ARM_VENDOR_WARN_FLAGS -w)
        set(AMBOOT_ARM_COMMON_DEFINES
            -DAMBOOT_PLATFORM_S32K144
            -DCPU_S32K144HFT0VLLT
            -DGCC
            -DDISABLE_MCAL_INTERMODULE_ASR_CHECK
            -DENABLE_FPU)

        # S32K144 project configuration (single copy, see sources.json).
        set(AMBOOT_S32K_CFG_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src/bsp/s32ds/Can_S32K144)
        set(AMBOOT_ARM_INCLUDE_COMMON
            ${AMBOOT_INC_BSP}
            ${AMBOOT_INC_APP}
            ${AMBOOT_INC_SVC}
            ${AMBOOT_INC_DRV}
            ${AMBOOT_INC_ROOT}
            ${AMBOOT_S32K_CFG_DIR}/generate/include
            ${AMBOOT_S32K_CFG_DIR}/board)
        set(AMBOOT_ARM_INCLUDE_PBL ${AMBOOT_ARM_INCLUDE_COMMON})
        set(AMBOOT_ARM_INCLUDE_SBL ${AMBOOT_ARM_INCLUDE_COMMON})

        set(AMBOOT_RTD_INCLUDE_DIRS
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
        list(TRANSFORM AMBOOT_RTD_INCLUDE_DIRS PREPEND "${AMBOOT_S32K1_RTD}/")

        # amboot_arm_object(<objects-var> <image> <class> <source>)
        #   <image>  pbl | sbl
        #   <class>  amboot (auto mcu bootloader) | vendor
        #   <source> relative to boot/, or absolute (RTD tree)
        # Appends the object path to <objects-var> in the caller's scope.
        function(amboot_arm_object objs_var image class source)
            if(IS_ABSOLUTE "${source}")
                set(_src "${source}")
            else()
                set(_src "${CMAKE_CURRENT_SOURCE_DIR}/${source}")
            endif()

            get_filename_component(_base "${_src}" NAME_WE)
            string(MD5 _hash "${_src}")
            string(SUBSTRING "${_hash}" 0 8 _hash)
            set(_obj "${AMBOOT_ARM_DIR}/${image}/${_base}_${_hash}.o")

            if(image STREQUAL "sbl")
                set(_image_defs)
            else()
                set(_image_defs -DAMBOOT_CLOCK_MCAL_PLL48)
                if(AMBOOT_SKIP_SECURITY_TEST)
                    message(WARNING "AMBOOT_SKIP_SECURITY_TEST=ON: PBL UDS security gate is DISABLED (test image only)")
                    list(APPEND _image_defs -DAMBOOT_SKIP_SECURITY=1)
                endif()
            endif()

            if(class STREQUAL "vendor")
                set(_warn ${AMBOOT_ARM_VENDOR_WARN_FLAGS})
            else()
                set(_warn ${AMBOOT_ARM_AMBOOT_WARN_FLAGS})
            endif()

            if(image STREQUAL "sbl")
                set(_roots ${AMBOOT_ARM_INCLUDE_SBL})
            else()
                set(_roots ${AMBOOT_ARM_INCLUDE_PBL})
            endif()
            set(_incs)
            foreach(_dir IN LISTS _roots)
                list(APPEND _incs "-I${_dir}")
            endforeach()
            foreach(_dir IN LISTS AMBOOT_RTD_INCLUDE_DIRS)
                list(APPEND _incs -isystem "${_dir}")
            endforeach()

            file(MAKE_DIRECTORY "${AMBOOT_ARM_DIR}/${image}")
            add_custom_command(
                OUTPUT ${_obj}
                COMMAND ${AMBOOT_ARM_GCC}
                        ${AMBOOT_ARM_ARCH_FLAGS} ${AMBOOT_ARM_CODE_FLAGS}
                        ${AMBOOT_ARM_COMMON_DEFINES} ${_image_defs}
                        ${_warn} ${_incs}
                        -MD -MF ${_obj}.d -c ${_src} -o ${_obj}
                DEPFILE ${_obj}.d
                DEPENDS ${_src}
                WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
                COMMENT "ARM ${image} ${class}: ${source}"
                VERBATIM)

            set(${objs_var} ${${objs_var}} ${_obj} PARENT_SCOPE)
        endfunction()

        # amboot_arm_image(<image> <objects-var> <linker-script>)
        #   Links the objects into amboot-<image>.elf / .bin and defines arm-<image>.
        function(amboot_arm_image image objs_var ld_script)
            set(_elf ${AMBOOT_ARM_DIR}/amboot-${image}.elf)
            set(_bin ${AMBOOT_ARM_DIR}/amboot-${image}.bin)
            set(_s19 ${AMBOOT_ARM_DIR}/amboot-${image}.s19)
            set(_map ${AMBOOT_ARM_DIR}/amboot-${image}.map)
            set(_objs ${${objs_var}})
            set(_linked ${_elf})
            if(image STREQUAL "sbl")
                set(_linked ${AMBOOT_ARM_DIR}/sbl-unsealed.elf)
                set(_raw ${AMBOOT_ARM_DIR}/sbl-unsealed.bin)
                set(_api ${AMBOOT_ARM_DIR}/sbl-api.bin)
                add_custom_command(
                    OUTPUT ${_elf}
                    BYPRODUCTS ${_raw} ${_api}
                    COMMAND ${AMBOOT_ARM_OBJCOPY} -O binary ${_linked} ${_raw}
                    COMMAND seal_sbl ${_raw} ${_api}
                    COMMAND ${AMBOOT_ARM_OBJCOPY} --update-section .sbl_api=${_api} ${_linked} ${_elf}
                    DEPENDS ${_linked} seal_sbl
                    VERBATIM)
            endif()

            add_custom_command(
                OUTPUT ${_linked} ${_map}
                COMMAND ${AMBOOT_ARM_GCC} ${AMBOOT_ARM_ARCH_FLAGS} -nostdlib
                        -T ${ld_script}
                        -Wl,--gc-sections -Wl,-Map=${_map}
                        -o ${_linked} ${_objs} -lgcc
                DEPENDS ${_objs} ${ld_script}
                WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
                VERBATIM)
            add_custom_command(
                OUTPUT ${_bin}
                COMMAND ${AMBOOT_ARM_OBJCOPY} -O binary ${_elf} ${_bin}
                DEPENDS ${_elf}
                VERBATIM)
            add_custom_command(
                OUTPUT ${_s19}
                COMMAND ${AMBOOT_ARM_OBJCOPY} -O srec --srec-forceS3 ${_elf} ${_s19}
                DEPENDS ${_elf}
                VERBATIM)
            add_custom_target(arm-${image} DEPENDS ${_elf} ${_bin} ${_s19})
        endfunction()

        # ---- PBL: full flash-mode stack (clock, CAN, pins, WDOG, time, IRQ, FTFC)
        set(AMBOOT_ARM_PBL_OBJS)
        foreach(_f IN LISTS ARM_PBL_CORE ARM_PBL_PROTO ARM_PBL_MCAL)
            amboot_arm_object(AMBOOT_ARM_PBL_OBJS pbl amboot ${_f})
        endforeach()
        foreach(_f IN LISTS ARM_PBL_RTD)
            amboot_arm_object(AMBOOT_ARM_PBL_OBJS pbl vendor "${AMBOOT_S32K1_RTD}/${_f}")
        endforeach()
        foreach(_f IN LISTS ARM_PBL_CONFIG)
            amboot_arm_object(AMBOOT_ARM_PBL_OBJS pbl vendor ${_f})
        endforeach()
        amboot_arm_object(AMBOOT_ARM_PBL_OBJS pbl amboot ${ARM_PBL_STARTUP})
        amboot_arm_image(pbl AMBOOT_ARM_PBL_OBJS "${CMAKE_CURRENT_SOURCE_DIR}/${ARM_PBL_LD}")

        # The APP cross-build only embeds the PBL and cannot run host tools.
        if(AMBOOT_PBL_ONLY)
            return()
        endif()

        # ---- SBL: flash capability and BootTable only
        add_executable(seal_sbl EXCLUDE_FROM_ALL tools/seal_sbl.c src/svc/crc32.c)
        target_include_directories(seal_sbl PRIVATE
            ${AMBOOT_INC_BSP} ${AMBOOT_INC_SVC} ${AMBOOT_INC_DRV})
        target_compile_definitions(seal_sbl PRIVATE AMBOOT_PLATFORM_S32K144)

        set(AMBOOT_ARM_SBL_OBJS)
        foreach(_f IN LISTS ARM_SBL_CORE ARM_SBL_MCAL)
            amboot_arm_object(AMBOOT_ARM_SBL_OBJS sbl amboot ${_f})
        endforeach()
        foreach(_f IN LISTS ARM_SBL_RTD)
            amboot_arm_object(AMBOOT_ARM_SBL_OBJS sbl vendor "${AMBOOT_S32K1_RTD}/${_f}")
        endforeach()
        foreach(_f IN LISTS ARM_SBL_CONFIG)
            amboot_arm_object(AMBOOT_ARM_SBL_OBJS sbl vendor ${_f})
        endforeach()
        amboot_arm_image(sbl AMBOOT_ARM_SBL_OBJS "${CMAKE_CURRENT_SOURCE_DIR}/${ARM_SBL_LD}")
    else()
        message(STATUS "arm-none-eabi-gcc/objcopy not found; ARM targets disabled")
    endif()
endif()
