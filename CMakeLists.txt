cmake_minimum_required(VERSION 3.20)
project(minipaint VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_compile_options(-Wall -Wextra)

# core and ui are never given SDL: the tests link only these two.
add_library(minipaint_core STATIC src/core/canvas.cpp src/core/draw.cpp src/core/tools.cpp)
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

add_executable(test_resize tests/test_resize.cpp)
target_link_libraries(test_resize PRIVATE minipaint_ui)
add_test(NAME resize COMMAND test_resize)

add_executable(test_palette tests/test_palette.cpp)
target_link_libraries(test_palette PRIVATE minipaint_ui)
add_test(NAME palette COMMAND test_palette)

find_program(XVFB_RUN xvfb-run)
find_program(XDOTOOL xdotool)
find_program(XWD xwd)
find_program(IM_CONVERT convert)
if(XVFB_RUN AND XDOTOOL AND XWD AND IM_CONVERT)
    foreach(check startup pencil palette secondary eyedropper line rectangle filled ellipse filled_ellipse edge resize)
        add_test(NAME smoke_${check}
                 COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/tests/smoke.sh ${check}
                         $<TARGET_FILE:minipaint> ${CMAKE_CURRENT_BINARY_DIR}/smoke_${check})
    endforeach()
else()
    message(STATUS "xvfb-run, xdotool, xwd or convert not found: the smoke checks are skipped")
endif()
