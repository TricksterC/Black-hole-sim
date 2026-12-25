cmake_minimum_required(VERSION 3.25)
project(black_hole_sim LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

include(FetchContent)
FetchContent_Declare(glm URL https://github.com/g-truc/glm/archive/refs/tags/1.0.3.tar.gz SYSTEM)
FetchContent_Declare(imgui URL https://github.com/ocornut/imgui/archive/refs/tags/v1.93.1.tar.gz SYSTEM)
FetchContent_MakeAvailable(glm imgui)

if(NOT EMSCRIPTEN)
  set(GLFW_BUILD_DOCS OFF)
  set(GLFW_BUILD_TESTS OFF)
  set(GLFW_BUILD_EXAMPLES OFF)
  set(GLFW_INSTALL OFF)
  # X11 only: it also runs under Wayland desktops and needs fewer build tools.
  set(GLFW_BUILD_WAYLAND OFF)
  FetchContent_Declare(glfw URL https://github.com/glfw/glfw/archive/refs/tags/3.4.tar.gz SYSTEM)
  FetchContent_MakeAvailable(glfw)
endif()

# Shaders, the sky, and the font of the desktop controls, are compiled into the binary.
file(GLOB SHADERS CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/shaders/*)
set(EMBED_FILES ${SHADERS} ${CMAKE_SOURCE_DIR}/assets/stars.bin ${CMAKE_SOURCE_DIR}/assets/milky_way.bin)
if(NOT EMSCRIPTEN)
  list(APPEND EMBED_FILES ${imgui_SOURCE_DIR}/misc/fonts/Roboto-Medium.ttf)
endif()
string(REPLACE ";" "|" EMBED_ARG "${EMBED_FILES}")
add_custom_command(
  OUTPUT ${CMAKE_BINARY_DIR}/embedded.cpp
  COMMAND ${CMAKE_COMMAND} "-DOUT=${CMAKE_BINARY_DIR}/embedded.cpp" "-DFILES=${EMBED_ARG}"
          -P ${CMAKE_SOURCE_DIR}/cmake/embed.cmake
  DEPENDS ${EMBED_FILES} ${CMAKE_SOURCE_DIR}/cmake/embed.cmake
  VERBATIM)

add_library(sim STATIC
  src/app.cpp
  src/blackbody.cpp
  src/camera.cpp
  src/fall.cpp
  src/gl_util.cpp
  src/kerr.cpp
  src/light_paths.cpp
  src/renderer.cpp
  src/sky.cpp
  src/window.cpp
  ${CMAKE_BINARY_DIR}/embedded.cpp)
target_include_directories(sim PUBLIC src)
target_link_libraries(sim PUBLIC glm::glm)
target_compile_options(sim PRIVATE -Wall -Wextra)

add_executable(black_hole src/main.cpp)
target_link_libraries(black_hole PRIVATE sim)
target_compile_options(black_hole PRIVATE -Wall -Wextra)

if(EMSCRIPTEN)
  # The web page has HTML controls; see web/.
  target_sources(black_hole PRIVATE src/web.cpp)
  target_compile_options(sim PUBLIC --use-port=contrib.glfw3 -fwasm-exceptions)
  target_link_options(sim PUBLIC --use-port=contrib.glfw3 -fwasm-exceptions)
  target_link_options(black_hole PRIVATE
    -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 -sALLOW_MEMORY_GROWTH=1
    # Left as written, since some apps cannot read squeezed link preview tags.
    -sMINIFY_HTML=0
    -sENVIRONMENT=web -sEXPORTED_RUNTIME_METHODS=ccall,HEAPF32,HEAPU8 --shell-file ${CMAKE_SOURCE_DIR}/web/shell.html)
  set_target_properties(black_hole PROPERTIES
    OUTPUT_NAME index SUFFIX .html
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/dist
    LINK_DEPENDS ${CMAKE_SOURCE_DIR}/web/shell.html)
  foreach(file style.css ui.js preview.jpg icon.png)
    configure_file(web/${file} ${CMAKE_SOURCE_DIR}/dist/${file} COPYONLY)
  endforeach()
else()
  # Desktop uses OpenGL ES 3 too, so the shaders are identical to the web ones.
  target_link_libraries(sim PUBLIC glfw GLESv2)

  add_library(imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp)
  target_include_directories(imgui PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
  target_compile_definitions(imgui PUBLIC IMGUI_IMPL_OPENGL_ES3)
  target_link_libraries(imgui PUBLIC glfw GLESv2)
  target_sources(black_hole PRIVATE src/ui.cpp src/png.cpp)
  target_include_directories(black_hole SYSTEM PRIVATE third_party)
  target_link_libraries(black_hole PRIVATE imgui)
endif()

if(NOT EMSCRIPTEN)
  enable_testing()
  add_executable(kerr_test tests/kerr_test.cpp)
  target_link_libraries(kerr_test PRIVATE sim)
  foreach(name formulas conservation capture deflection disk delay)
    add_test(NAME kerr_${name} COMMAND kerr_test ${name})
  endforeach()
  add_executable(light_path_test tests/light_path_test.cpp)
  target_link_libraries(light_path_test PRIVATE sim)
  add_test(NAME light_paths COMMAND light_path_test)
  add_executable(fall_test tests/fall_test.cpp)
  target_link_libraries(fall_test PRIVATE sim)
  foreach(name path same "sky 0" "sky 0.5" "sky 0.9" "sky 0.998")
    string(REPLACE " " "_" id ${name})
    separate_arguments(arguments UNIX_COMMAND ${name})
    add_test(NAME fall_${id} COMMAND fall_test ${arguments})
    set_tests_properties(fall_${id} PROPERTIES SKIP_RETURN_CODE 77)
  endforeach()
  add_executable(sky_test tests/sky_test.cpp)
  target_link_libraries(sky_test PRIVATE sim)
  add_test(NAME sky COMMAND sky_test)
  add_executable(scaler_test tests/scaler_test.cpp)
  target_link_libraries(scaler_test PRIVATE sim)
  add_test(NAME resolution_scaler COMMAND scaler_test)
  add_executable(source_test tests/source_test.cpp)
  target_link_libraries(source_test PRIVATE sim)
  add_test(NAME pixel_sources COMMAND source_test)
  set_tests_properties(pixel_sources PROPERTIES SKIP_RETURN_CODE 77)
  add_executable(render_test tests/render_test.cpp)
  target_link_libraries(render_test PRIVATE sim)
  foreach(spin 0 0.5 0.9 0.998)
    add_test(NAME render_shadow_${spin} COMMAND render_test ${spin})
    set_tests_properties(render_shadow_${spin} PROPERTIES SKIP_RETURN_CODE 77)
  endforeach()
endif()
