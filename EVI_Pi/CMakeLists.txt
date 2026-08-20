# Generated Cmake Pico project file

cmake_minimum_required(VERSION 3.13)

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
set(sdkVersion 2.3.0)
set(toolchainVersion 14_2_Rel1)
set(picotoolVersion 2.3.0)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
set(PICO_BOARD pico2_w CACHE STRING "Board type")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

project(EVI_Pi C CXX ASM)

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()

# pico lfs
add_subdirectory(libs/pico-lfs)
add_subdirectory(libs/minIni)

if (TARGET tinyusb_device)
    # Add executable. Default name is the project name, version 0.1
    add_executable(EVI_Pi
        EVI_Pi.c
        usb_descriptors.c
        config.c
        menu.c
        usb_midi2.c
        inputs.c
        outputs.c
    )

    pico_set_program_name(EVI_Pi "EVI_Pi")
    pico_set_program_version(EVI_Pi "0.1")

    # Generate PIO header
    pico_generate_pio_header(EVI_Pi ${CMAKE_CURRENT_LIST_DIR}/octave_shift_reg_in.pio)
    pico_generate_pio_header(EVI_Pi ${CMAKE_CURRENT_LIST_DIR}/octave_shift_reg_out.pio)

    # Modify the below lines to enable/disable output over UART/USB
    pico_enable_stdio_uart(EVI_Pi 0)
    pico_enable_stdio_usb(EVI_Pi 1)

    # Add libraries to the build
    target_link_libraries(EVI_Pi PRIVATE
        pico_stdlib
        pico_cyw43_arch_none
        pico_btstack_cyw43
        pico_sync
        pico_time
        hardware_pio
        hardware_adc
        hardware_i2c
        hardware_sync
        tinyusb_board
        tinyusb_device
        minIni
        pico-lfs
    )
    # Add the standard include files to the build
    target_include_directories(
        EVI_Pi PRIVATE ${CMAKE_CURRENT_LIST_DIR}
    )
    target_compile_definitions(EVI_Pi PRIVATE
        LFS_THREADSAFE=1
        LFS_NO_DEBUG=1
        LFS_NO_ASSERT=1
        PICO_CYW43_SUPPORTED=1
    )
    pico_add_extra_outputs(EVI_Pi)
elseif(PICO_ON_DEVICE)
    message(warning "Skipping because TinyUSB submodule is not initialized in the SDK")
endif()

string(APPEND CMAKE_EXE_LINKER_FLAGS " -Wl,--print-memory-usage")