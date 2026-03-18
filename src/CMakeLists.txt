# SX126x Driver
set(SX126X_ENABLE_BPSK OFF CACHE BOOL "Enable BPSK")
set(SX126X_ENABLE_LR_FHSS OFF CACHE BOOL "Enable LR-FHSS")

add_subdirectory(../sx126x_driver sx126x_driver_build)

## Add HAL
add_subdirectory(../sx126x_driver/hal/pico sx126x_hal_build)

add_executable(pico_lora
    main.c
)

target_link_libraries(pico_lora
    sx126x_driver
    sx126x_hal
    hardware_spi
    hardware_gpio
    pico_stdlib
)

# Incluir directorios necesarios
target_include_directories(pico_lora PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

pico_enable_stdio_usb(pico_lora 1)
pico_enable_stdio_uart(pico_lora 0)

pico_add_extra_outputs(pico_lora)
