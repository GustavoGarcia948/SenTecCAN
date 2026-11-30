# Generated Cmake Pico project file

cmake_minimum_required(VERSION 3.18)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Initialise pico_sdk from installed location
# (note this can come from environment, CMake cache etc)

# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.3.1)
set(toolchainVersion 15_2_Rel1)
set(picotoolVersion 2.3.1)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
set(PICO_BOARD pico CACHE STRING "Board type")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

project(SenTecCAN C CXX ASM)

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()

if (NOT PICO_BOARD STREQUAL "pico")
    message(FATAL_ERROR "This application requires the original Raspberry Pi Pico (PICO_BOARD=pico).")
endif()

# Fetch the pinned kernel and use its Pico SDK-aware RP2040 port.
include(FetchContent)
set(FREERTOS_CONFIG_FILE_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}")
FetchContent_Declare(freertos_kernel
        GIT_REPOSITORY https://github.com/FreeRTOS/FreeRTOS-Kernel.git
        GIT_TAG V11.2.0
        GIT_SHALLOW TRUE
        GIT_SUBMODULES ""
        SOURCE_SUBDIR portable/ThirdParty/GCC/RP2040
)
FetchContent_MakeAvailable(freertos_kernel)

# Add executable. Default name is the project name, version 0.1

add_executable(SenTecCAN
        main.c
        canfd/drv_spi.c
        canfd/drv_canfdspi_api.c
        canfd/can_loopback.c
)

pico_set_program_name(SenTecCAN "SenTecCAN")
pico_set_program_version(SenTecCAN "0.1")

# Modify the below lines to enable/disable output over UART/USB
pico_enable_stdio_uart(SenTecCAN 0)
pico_enable_stdio_usb(SenTecCAN 1)

# Allow picotool (Run Project) to reboot the running firmware into BOOTSEL.
target_compile_definitions(SenTecCAN PRIVATE
        PICO_ENABLE_USB_RESET_VIA_VENDOR_INTERFACE=1
        PICO_ENABLE_USB_RESET_VIA_BAUD_RATE=1
        PICO_STDIO_USB_CONNECT_WAIT_TIMEOUT_MS=0
)

# Add the standard library to the build
target_link_libraries(SenTecCAN
        pico_stdlib
        hardware_spi
        hardware_pio
        FreeRTOS-Kernel-Static)

# Add the standard include files to the build
target_include_directories(SenTecCAN PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}
        ${CMAKE_CURRENT_LIST_DIR}/canfd
)

pico_add_extra_outputs(SenTecCAN)
