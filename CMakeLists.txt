cmake_minimum_required(VERSION 3.20)
project(minipaint VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Optimised unless a build type is asked for: -DCMAKE_BUILD_TYPE=Debug gives a
# build with no optimisation and with debug information.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Debug, Release, RelWithDebInfo or MinSizeRel" FORCE)
endif()

add_compile_options(-Wall -Wextra)

# core and ui are never given SDL: the tests link only these two.
add_library(minipaint_core STATIC src/core/canvas.cpp src/core/checksum.cpp src/core/deflate.cpp src/core/draw.cpp
            src/core/history.cpp src/core/inflate.cpp src/core/layers.cpp src/core/png.cpp src/core/tools.cpp)
target_include_directories(minipaint_core PUBLIC src)

add_library(minipaint_ui STATIC src/ui/app.cpp src/ui/palette.cpp src/ui/pixels.cpp src/ui/resize.cpp
            src/ui/toolbox.cpp)
target_link_libraries(minipaint_ui PUBLIC minipaint_core)

find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
add_executable(minipaint src/sdl/main.cpp)
target_link_libraries(minipaint PRIVATE minipaint_ui PkgConfig::SDL2)

enable_testing()

add_executable(test_canvas tests/test_canvas.cpp)
target_link_libraries(test_canvas PRIVATE minipaint_core)
add_test(NAME canvas COMMAND test_canvas)

add_executable(test_draw tests/test_draw.cpp)
target_link_libraries(test_draw PRIVATE minipaint_core)
add_test(NAME draw COMMAND test_draw)

add_executable(test_history tests/test_history.cpp)
target_link_libraries(test_history PRIVATE minipaint_core)
add_test(NAME history COMMAND test_history)

add_executable(test_layers tests/test_layers.cpp)
target_link_libraries(test_layers PRIVATE minipaint_ui)
add_test(NAME layers COMMAND test_layers)

add_executable(test_app tests/test_app.cpp)
target_link_libraries(test_app PRIVATE minipaint_ui)
add_test(NAME app COMMAND test_app)

add_executable(test_toolbox tests/test_toolbox.cpp)
target_link_libraries(test_toolbox PRIVATE minipaint_ui)
add_test(NAME toolbox COMMAND test_toolbox)

add_executable(test_line tests/test_line.cpp)
target_link_libraries(test_line PRIVATE minipaint_ui)
add_test(NAME line COMMAND test_line)

add_executable(test_rectangle tests/test_rectangle.cpp)
target_link_libraries(test_rectangle PRIVATE minipaint_ui)
add_test(NAME rectangle COMMAND test_rectangle)

add_executable(test_ellipse tests/test_ellipse.cpp)
target_link_libraries(test_ellipse PRIVATE minipaint_ui)
add_test(NAME ellipse COMMAND test_ellipse)

add_executable(test_fill tests/test_fill.cpp)
target_link_libraries(test_fill PRIVATE minipaint_ui)
add_test(NAME fill COMMAND test_fill)

add_executable(test_select tests/test_select.cpp)
target_link_libraries(test_select PRIVATE minipaint_ui)
add_test(NAME select COMMAND test_select)

add_executable(test_move tests/test_move.cpp)
target_link_libraries(test_move PRIVATE minipaint_ui)
add_test(NAME move COMMAND test_move)

add_executable(test_delete tests/test_delete.cpp)
target_link_libraries(test_delete PRIVATE minipaint_ui)
add_test(NAME delete COMMAND test_delete)

add_executable(test_clipboard tests/test_clipboard.cpp)
target_link_libraries(test_clipboard PRIVATE minipaint_ui)
add_test(NAME clipboard COMMAND test_clipboard)

add_executable(test_undo tests/test_undo.cpp)
target_link_libraries(test_undo PRIVATE minipaint_ui)
add_test(NAME undo COMMAND test_undo)

add_executable(test_save tests/test_save.cpp)
target_link_libraries(test_save PRIVATE minipaint_ui)
add_test(NAME save COMMAND test_save ${CMAKE_CURRENT_BINARY_DIR}/save_files)

add_executable(test_resize tests/test_resize.cpp)
target_link_libraries(test_resize PRIVATE minipaint_ui)
add_test(NAME resize COMMAND test_resize)

add_executable(test_palette tests/test_palette.cpp)
target_link_libraries(test_palette PRIVATE minipaint_ui)
add_test(NAME palette COMMAND test_palette)

add_executable(test_checksum tests/test_checksum.cpp)
target_link_libraries(test_checksum PRIVATE minipaint_core)
add_test(NAME checksum COMMAND test_checksum)

add_executable(test_deflate tests/test_deflate.cpp)
target_link_libraries(test_deflate PRIVATE minipaint_core)
add_test(NAME deflate COMMAND test_deflate)

add_executable(test_inflate tests/test_inflate.cpp)
target_link_libraries(test_inflate PRIVATE minipaint_core)
add_test(NAME inflate COMMAND test_inflate)

add_executable(test_png tests/test_png.cpp)
target_link_libraries(test_png PRIVATE minipaint_core)
add_test(NAME png COMMAND test_png ${CMAKE_CURRENT_BINARY_DIR}/png_files)

add_executable(test_png_read tests/test_png_read.cpp)
target_link_libraries(test_png_read PRIVATE minipaint_core)
add_test(NAME png_read COMMAND test_png_read ${CMAKE_CURRENT_BINARY_DIR}/png_read_files)

find_program(XVFB_RUN xvfb-run)
find_program(XDOTOOL xdotool)
find_program(XWD xwd)
find_program(IM_CONVERT convert)

# Has ImageMagick open the PNG files we write.
add_executable(test_png_convert tests/test_png_convert.cpp)
target_link_libraries(test_png_convert PRIVATE minipaint_core)
if(IM_CONVERT)
    add_test(NAME png_convert COMMAND test_png_convert ${IM_CONVERT} ${CMAKE_CURRENT_BINARY_DIR}/png_convert)
else()
    message(STATUS "convert not found: the png_convert test is skipped")
endif()

if(XVFB_RUN AND XDOTOOL AND XWD AND IM_CONVERT)
    foreach(check startup pencil undo redo undo_shape undo_resize undo_move undo_delete undo_paste palette secondary eyedropper line rectangle filled ellipse filled_ellipse fill layer layer_pick layer_delete layer_hide layer_move select move
            delete paste cut edge resize open open_new open_refused save save_opened save_refused)
        add_test(NAME smoke_${check}
                 COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/tests/smoke.sh ${check}
                         $<TARGET_FILE:minipaint> ${CMAKE_CURRENT_BINARY_DIR}/smoke_${check})
    endforeach()
else()
    message(STATUS "xvfb-run, xdotool, xwd or convert not found: the smoke checks are skipped")
endif()
