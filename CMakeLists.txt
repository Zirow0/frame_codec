cmake_minimum_required(VERSION 3.15)
project(frame_codec C)

add_library(frame_codec STATIC
    src/frame_codec.c
    src/cobs.c
    src/crc32_soft.c
)

target_include_directories(frame_codec
    PUBLIC  include
    PRIVATE src
)

target_compile_options(frame_codec PRIVATE
    -std=c18
    -Wall
    -Wextra
)
