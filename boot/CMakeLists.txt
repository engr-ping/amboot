cmake_minimum_required(VERSION 3.20)
project(aboot C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

include(CTest)

option(ABOOT_BUILD_TESTS "Build host simulation tests with the host C compiler" ON)
option(ABOOT_BUILD_ARM "Build S32K144 PBL/SBL images with arm-none-eabi-gcc" ON)
# TEST BUILD ONLY: skip UDS SecurityAccess in the PBL (bench testing without a
# seed/key exchange).  Leave OFF for any image that leaves the lab.
option(ABOOT_SKIP_SECURITY_TEST "TEST ONLY: skip the UDS security gate in the PBL" OFF)
# Optional cache overrides:
#   -DABOOT_ARM_GCC=/path/to/arm-none-eabi-gcc
#   -DABOOT_ARM_OBJCOPY=/path/to/arm-none-eabi-objcopy

# ---------------------------------------------------------------------------
# Single source manifest (shared with the S32DS project generator)
# ---------------------------------------------------------------------------
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/sources.json" ABOOT_MANIFEST)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/sources.json")

# aboot_json_list(<out> <key> [<key> ...]): read a JSON string array into a CMake list.
function(aboot_json_list out_var)
    string(JSON _arr GET "${ABOOT_MANIFEST}" ${ARGN})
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

# aboot_json_string(<out> <key> [<key> ...]): read a JSON string value.
function(aboot_json_string out_var)
    string(JSON _v GET "${ABOOT_MANIFEST}" ${ARGN})
    set(${out_var} "${_v}" PARENT_SCOPE)
endfunction()

aboot_json_list(HOST_PBL_CORE host pbl_core)
aboot_json_list(HOST_SBL_CORE host sbl_core)
aboot_json_list(HOST_PROTO    host proto)
aboot_json_list(HOST_SIM      host sim)
aboot_json_list(HOST_TABLE    host table)

aboot_json_list(ARM_PBL_CORE    arm pbl_core)
aboot_json_list(ARM_PBL_PROTO   arm pbl_proto)
aboot_json_list(ARM_PBL_MCAL    arm pbl_mcal)
aboot_json_list(ARM_PBL_RTD     arm pbl_rtd)
aboot_json_list(ARM_PBL_CONFIG  arm pbl_config)
aboot_json_list(ARM_SBL_CORE    arm sbl_core)
aboot_json_list(ARM_SBL_MCAL    arm sbl_mcal)
aboot_json_list(ARM_SBL_RTD     arm sbl_rtd)
aboot_json_list(ARM_SBL_CONFIG  arm sbl_config)
aboot_json_string(ARM_RTD_ROOT arm rtd_root)
aboot_json_string(ARM_PBL_STARTUP arm pbl_startup)
aboot_json_string(ARM_PBL_LD      arm pbl_ld)
aboot_json_string(ARM_SBL_LD      arm sbl_ld)

set(ABOOT_INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/hal/pal/sim
    ${CMAKE_CURRENT_SOURCE_DIR}/tests
)

# ---------------------------------------------------------------------------
# Host simulation tests (default: host gcc/cc + CTest)
# ---------------------------------------------------------------------------
if(ABOOT_BUILD_TESTS)
    enable_testing()

    add_library(aboot_host_pbl STATIC
        ${HOST_PBL_CORE} ${HOST_PROTO} ${HOST_SIM} ${HOST_TABLE}
    )
    target_include_directories(aboot_host_pbl PUBLIC ${ABOOT_INCLUDE_DIRS})
    target_compile_definitions(aboot_host_pbl PUBLIC ABOOT_PLATFORM_SIM)
    target_compile_options(aboot_host_pbl PRIVATE -Wall -Wextra -Werror)

    add_library(aboot_host_sbl STATIC
        ${HOST_SBL_CORE} ${HOST_PROTO} ${HOST_SIM} ${HOST_TABLE}
    )
    target_include_directories(aboot_host_sbl PUBLIC ${ABOOT_INCLUDE_DIRS})
    target_compile_definitions(aboot_host_sbl PUBLIC
        ABOOT_PLATFORM_SIM
        ABOOT_TARGET_SBL
    )
    target_compile_options(aboot_host_sbl PRIVATE -Wall -Wextra -Werror)

    add_library(aboot_host_persist STATIC
        ${HOST_PBL_CORE} ${HOST_PROTO} ${HOST_SIM} ${HOST_TABLE}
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
    aboot_add_host_test(test_can_raw test_can_raw.c aboot_host_pbl)
    aboot_add_host_test(test_uds_pbl test_uds_pbl.c aboot_host_pbl)
    aboot_add_host_test(test_boot_persist test_boot_persist.c aboot_host_persist)
    aboot_add_host_test(test_uds_sbl test_uds_sbl.c aboot_host_sbl)
endif()

# ---------------------------------------------------------------------------
# Optional S32K144 cross build (arm-none-eabi-gcc, GNU ld scripts)
#
# Every .c / .S file is compiled to its own object by a custom command, then
# the image is linked from those objects.  Two source classes:
#   aboot   - this repository: -Wall -Wextra -Werror
#   vendor  - RTD sources and the generated/board configuration: -w
# RTD headers are on -isystem; the S32K144 generate/board configuration and
# the aboot headers are on -I.  The RTD tree location is the cache variable
#   ABOOT_S32K1_RTD   (override with -DABOOT_S32K1_RTD=<path>)
# ---------------------------------------------------------------------------
if(ABOOT_BUILD_ARM)
    if(NOT ABOOT_ARM_GCC)
        find_program(ABOOT_ARM_GCC NAMES arm-none-eabi-gcc)
    endif()
    if(NOT ABOOT_ARM_OBJCOPY)
        find_program(ABOOT_ARM_OBJCOPY NAMES arm-none-eabi-objcopy)
    endif()

    if(ABOOT_ARM_GCC AND ABOOT_ARM_OBJCOPY)
        set(ABOOT_S32K1_RTD "${CMAKE_CURRENT_SOURCE_DIR}/${ARM_RTD_ROOT}" CACHE PATH
            "RTD module root (repo copy of the used SDK files, hal/mcal)")

        set(ABOOT_ARM_DIR ${CMAKE_CURRENT_BINARY_DIR}/arm)
        file(MAKE_DIRECTORY ${ABOOT_ARM_DIR})

        set(ABOOT_ARM_ARCH_FLAGS -mcpu=cortex-m4 -mthumb -mfloat-abi=soft)
        set(ABOOT_ARM_CODE_FLAGS
            -std=c99 -Os -g -ffreestanding -fno-builtin
            -fdata-sections -ffunction-sections)
        set(ABOOT_ARM_ABOOT_WARN_FLAGS -Wall -Wextra -Werror)
        set(ABOOT_ARM_VENDOR_WARN_FLAGS -w)
        set(ABOOT_ARM_COMMON_DEFINES
            -DABOOT_PLATFORM_S32K144
            -DCPU_S32K144HFT0VLLT
            -DGCC
            -DDISABLE_MCAL_INTERMODULE_ASR_CHECK
            -DENABLE_FPU)

        # S32K144 project configuration (single copy, see sources.json).
        set(ABOOT_S32K_CFG_DIR ${CMAKE_CURRENT_SOURCE_DIR}/hal/s32ds/Can_S32K144)
        set(ABOOT_ARM_INCLUDE_DIRS
            ${CMAKE_CURRENT_SOURCE_DIR}/include
            ${CMAKE_CURRENT_SOURCE_DIR}
            ${CMAKE_CURRENT_SOURCE_DIR}/hal
            ${ABOOT_S32K_CFG_DIR}/generate/include
            ${ABOOT_S32K_CFG_DIR}/board)

        set(ABOOT_RTD_INCLUDE_DIRS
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
        list(TRANSFORM ABOOT_RTD_INCLUDE_DIRS PREPEND "${ABOOT_S32K1_RTD}/")

        # aboot_arm_object(<objects-var> <image> <class> <source>)
        #   <image>  pbl | sbl
        #   <class>  aboot | vendor
        #   <source> relative to boot/, or absolute (RTD tree)
        # Appends the object path to <objects-var> in the caller's scope.
        function(aboot_arm_object objs_var image class source)
            if(IS_ABSOLUTE "${source}")
                set(_src "${source}")
            else()
                set(_src "${CMAKE_CURRENT_SOURCE_DIR}/${source}")
            endif()

            get_filename_component(_base "${_src}" NAME_WE)
            string(MD5 _hash "${_src}")
            string(SUBSTRING "${_hash}" 0 8 _hash)
            set(_obj "${ABOOT_ARM_DIR}/${image}/${_base}_${_hash}.o")

            if(image STREQUAL "sbl")
                set(_image_defs -DABOOT_TARGET_SBL)
            else()
                set(_image_defs -DABOOT_CLOCK_MCAL_PLL48)
                if(ABOOT_SKIP_SECURITY_TEST)
                    message(WARNING "ABOOT_SKIP_SECURITY_TEST=ON: PBL UDS security gate is DISABLED (test image only)")
                    list(APPEND _image_defs -DABOOT_SKIP_SECURITY=1)
                endif()
            endif()

            if(class STREQUAL "vendor")
                set(_warn ${ABOOT_ARM_VENDOR_WARN_FLAGS})
            else()
                set(_warn ${ABOOT_ARM_ABOOT_WARN_FLAGS})
            endif()

            set(_incs)
            foreach(_dir IN LISTS ABOOT_ARM_INCLUDE_DIRS)
                list(APPEND _incs "-I${_dir}")
            endforeach()
            foreach(_dir IN LISTS ABOOT_RTD_INCLUDE_DIRS)
                list(APPEND _incs -isystem "${_dir}")
            endforeach()

            file(MAKE_DIRECTORY "${ABOOT_ARM_DIR}/${image}")
            add_custom_command(
                OUTPUT ${_obj}
                COMMAND ${ABOOT_ARM_GCC}
                        ${ABOOT_ARM_ARCH_FLAGS} ${ABOOT_ARM_CODE_FLAGS}
                        ${ABOOT_ARM_COMMON_DEFINES} ${_image_defs}
                        ${_warn} ${_incs}
                        -MD -MF ${_obj}.d -c ${_src} -o ${_obj}
                DEPFILE ${_obj}.d
                DEPENDS ${_src}
                WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
                COMMENT "ARM ${image} ${class}: ${source}"
                VERBATIM)

            set(${objs_var} ${${objs_var}} ${_obj} PARENT_SCOPE)
        endfunction()

        # aboot_arm_image(<image> <objects-var> <linker-script>)
        #   Links the objects into aboot-<image>.elf / .bin and defines arm-<image>.
        function(aboot_arm_image image objs_var ld_script)
            set(_elf ${ABOOT_ARM_DIR}/aboot-${image}.elf)
            set(_bin ${ABOOT_ARM_DIR}/aboot-${image}.bin)
            set(_s19 ${ABOOT_ARM_DIR}/aboot-${image}.s19)
            set(_map ${ABOOT_ARM_DIR}/aboot-${image}.map)
            set(_objs ${${objs_var}})

            add_custom_command(
                OUTPUT ${_elf} ${_map}
                COMMAND ${ABOOT_ARM_GCC} ${ABOOT_ARM_ARCH_FLAGS} -nostdlib
                        -T ${ld_script}
                        -Wl,--gc-sections -Wl,-Map=${_map}
                        -o ${_elf} ${_objs} -lgcc
                DEPENDS ${_objs} ${ld_script}
                WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
                VERBATIM)
            add_custom_command(
                OUTPUT ${_bin}
                COMMAND ${ABOOT_ARM_OBJCOPY} -O binary ${_elf} ${_bin}
                DEPENDS ${_elf}
                VERBATIM)
            add_custom_command(
                OUTPUT ${_s19}
                COMMAND ${ABOOT_ARM_OBJCOPY} -O srec --srec-forceS3 ${_elf} ${_s19}
                DEPENDS ${_elf}
                VERBATIM)
            add_custom_target(arm-${image} DEPENDS ${_elf} ${_bin} ${_s19})
        endfunction()

        # ---- PBL: full flash-mode stack (clock, CAN, pins, WDOG, time, IRQ, FTFC)
        set(ABOOT_ARM_PBL_OBJS)
        foreach(_f IN LISTS ARM_PBL_CORE ARM_PBL_PROTO ARM_PBL_MCAL)
            aboot_arm_object(ABOOT_ARM_PBL_OBJS pbl aboot ${_f})
        endforeach()
        foreach(_f IN LISTS ARM_PBL_RTD)
            aboot_arm_object(ABOOT_ARM_PBL_OBJS pbl vendor "${ABOOT_S32K1_RTD}/${_f}")
        endforeach()
        foreach(_f IN LISTS ARM_PBL_CONFIG)
            aboot_arm_object(ABOOT_ARM_PBL_OBJS pbl vendor ${_f})
        endforeach()
        aboot_arm_object(ABOOT_ARM_PBL_OBJS pbl aboot ${ARM_PBL_STARTUP})
        aboot_arm_image(pbl ABOOT_ARM_PBL_OBJS "${CMAKE_CURRENT_SOURCE_DIR}/${ARM_PBL_LD}")

        # ---- SBL: flash capability and BootTable only
        set(ABOOT_ARM_SBL_OBJS)
        foreach(_f IN LISTS ARM_SBL_CORE ARM_SBL_MCAL)
            aboot_arm_object(ABOOT_ARM_SBL_OBJS sbl aboot ${_f})
        endforeach()
        foreach(_f IN LISTS ARM_SBL_RTD)
            aboot_arm_object(ABOOT_ARM_SBL_OBJS sbl vendor "${ABOOT_S32K1_RTD}/${_f}")
        endforeach()
        foreach(_f IN LISTS ARM_SBL_CONFIG)
            aboot_arm_object(ABOOT_ARM_SBL_OBJS sbl vendor ${_f})
        endforeach()
        aboot_arm_image(sbl ABOOT_ARM_SBL_OBJS "${CMAKE_CURRENT_SOURCE_DIR}/${ARM_SBL_LD}")
    else()
        message(STATUS "arm-none-eabi-gcc/objcopy not found; ARM targets disabled")
    endif()
endif()
