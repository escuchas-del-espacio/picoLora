cmake_minimum_required(VERSION 3.25)

include(pico_sdk_import.cmake)
project(pico_lora C CXX ASM)

pico_sdk_init()

add_subdirectory("src")
