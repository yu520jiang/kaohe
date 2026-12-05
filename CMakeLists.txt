cmake_minimum_required(VERSION 3.16)

project(red_blue_video_selection LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(OpenCV REQUIRED COMPONENTS core imgproc imgcodecs videoio)

if(MSVC)
    add_compile_options(/W4 /permissive- /utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_executable(color_mask_demo
    src/main.cpp
    src/app/color_mask_demo.cpp
    src/app/video_annotator.cpp
    src/algorithm/color_segmenter.cpp
    src/algorithm/contour_extractor.cpp
    src/util/output_utils.cpp
)

target_include_directories(color_mask_demo
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${OpenCV_INCLUDE_DIRS}
)
target_link_libraries(color_mask_demo PRIVATE ${OpenCV_LIBS})

# GCC 8 needs an explicit filesystem library; Ubuntu 22.04 ships GCC 11.
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 9.0)
    target_link_libraries(color_mask_demo PRIVATE stdc++fs)
endif()

install(TARGETS color_mask_demo RUNTIME DESTINATION bin)
