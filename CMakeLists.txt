cmake_minimum_required(VERSION 3.16)

project(ImageDealAppliance LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(image_denoise_app
    src/denoise_main.cpp
    src/app.cpp
    src/bmp_image.cpp
    src/image_ops.cpp
)

add_executable(image_enhance_app
    src/enhance_main.cpp
    src/app.cpp
    src/bmp_image.cpp
    src/image_ops.cpp
)

target_include_directories(image_denoise_app PRIVATE src)
target_include_directories(image_enhance_app PRIVATE src)

if (MSVC)
    target_compile_options(image_denoise_app PRIVATE /W4 /permissive-)
    target_compile_options(image_enhance_app PRIVATE /W4 /permissive-)
else()
    target_compile_options(image_denoise_app PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(image_enhance_app PRIVATE -Wall -Wextra -Wpedantic)
endif()