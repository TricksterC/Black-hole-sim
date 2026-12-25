cmake_minimum_required(VERSION 3.24)
project(black_hole_sim LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

include(FetchContent)
FetchContent_Declare(glm URL https://github.com/g-truc/glm/archive/refs/tags/1.0.3.tar.gz)
FetchContent_Declare(imgui URL https://github.com/ocornut/imgui/archive/refs/tags/v1.93.1.tar.gz)
FetchContent_MakeAvailable(glm imgui)

if(NOT EMSCRIPTEN)
  set(GLFW_BUILD_DOCS OFF)
  set(GLFW_BUILD_TESTS OFF)
  set(GLFW_BUILD_EXAMPLES OFF)
  set(GLFW_INSTALL OFF)
  # X11 only: it also runs under Wayland desktops and needs fewer build tools.
  set(GLFW_BUILD_WAYLAND OFF)
  FetchContent_Declare(glfw URL https://github.com/glfw/glfw/archive/refs/tags/3.4.tar.gz)
  FetchContent_MakeAvailable(glfw)
endif()

# Shaders are compiled into the binary.
file(GLOB SHADERS CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/shaders/*)
set(EMBED_FILES ${SHADERS})
string(REPLACE ";" "|" EMBED_ARG "${EMBED_FILES}")
add_custom_command(
  OUTPUT ${CMAKE_BINARY_DIR}/embedded.cpp
  COMMAND ${CMAKE_COMMAND} "-DOUT=${CMAKE_BINARY_DIR}/embedded.cpp" "-DFILES=${EMBED_ARG}"
          -P ${CMAKE_SOURCE_DIR}/cmake/embed.cmake
  DEPENDS ${EMBED_FILES} ${CMAKE_SOURCE_DIR}/cmake/embed.cmake
  VERBATIM)

add_library(sim STATIC
  src/blackbody.cpp
  src/camera.cpp
  src/gl_util.cpp
  src/kerr.cpp
  src/renderer.cpp
  src/window.cpp
  ${CMAKE_BINARY_DIR}/embedded.cpp)
target_include_directories(sim PUBLIC src)
target_link_libraries(sim PUBLIC glm::glm)
target_compile_options(sim PRIVATE -Wall -Wextra)

add_executable(black_hole src/main.cpp)
target_link_libraries(black_hole PRIVATE sim)
target_compile_options(black_hole PRIVATE -Wall -Wextra)

if(EMSCRIPTEN)
  target_compile_options(sim PUBLIC --use-port=contrib.glfw3)
  target_link_options(sim PUBLIC --use-port=contrib.glfw3)
  target_link_options(black_hole PRIVATE
    -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 -sALLOW_MEMORY_GROWTH=1
    -sENVIRONMENT=web --shell-file ${CMAKE_SOURCE_DIR}/web/shell.html)
  set_target_properties(black_hole PROPERTIES
    OUTPUT_NAME index SUFFIX .html
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/dist
    LINK_DEPENDS ${CMAKE_SOURCE_DIR}/web/shell.html)
else()
  # Desktop uses OpenGL ES 3 too, so the shaders are identical to the web ones.
  target_link_libraries(sim PUBLIC glfw GLESv2)
endif()

if(NOT EMSCRIPTEN)
  enable_testing()
  add_executable(kerr_test tests/kerr_test.cpp)
  target_link_libraries(kerr_test PRIVATE sim)
  foreach(name formulas conservation capture deflection disk)
    add_test(NAME kerr_${name} COMMAND kerr_test ${name})
  endforeach()
  add_executable(render_test tests/render_test.cpp)
  target_link_libraries(render_test PRIVATE sim)
  foreach(spin 0 0.5 0.9 0.998)
    add_test(NAME render_shadow_${spin} COMMAND render_test ${spin})
    set_tests_properties(render_shadow_${spin} PROPERTIES SKIP_RETURN_CODE 77)
  endforeach()
endif()
