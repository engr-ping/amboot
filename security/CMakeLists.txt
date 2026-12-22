cmake_minimum_required(VERSION 3.20)
project(uds27_security C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(UDS27_BUILD_TESTS "Build uds27_security host tests" ON)

add_library(uds27_security SHARED uds27_security.c)
target_compile_definitions(uds27_security PRIVATE UDS27_SECURITY_EXPORTS)
target_include_directories(uds27_security PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
set_target_properties(uds27_security PROPERTIES
    OUTPUT_NAME "uds27_security"
    WINDOWS_EXPORT_ALL_SYMBOLS OFF)

if(MSVC)
    target_compile_options(uds27_security PRIVATE /W4 /WX)
else()
    target_compile_options(uds27_security PRIVATE -Wall -Wextra -Werror)
endif()

if(UDS27_BUILD_TESTS)
    enable_testing()

    add_executable(test_uds27_security tests/test_uds27_security.c)
    target_link_libraries(test_uds27_security PRIVATE uds27_security)
    target_include_directories(test_uds27_security PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

    if(MSVC)
        target_compile_options(test_uds27_security PRIVATE /W4 /WX)
    else()
        target_compile_options(test_uds27_security PRIVATE -Wall -Wextra -Werror)
    endif()

    if(WIN32)
        add_custom_command(TARGET test_uds27_security POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    $<TARGET_FILE:uds27_security>
                    $<TARGET_FILE_DIR:test_uds27_security>)
    endif()

    add_test(NAME test_uds27_security COMMAND test_uds27_security)
endif()
