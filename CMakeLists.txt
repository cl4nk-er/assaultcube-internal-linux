cmake_minimum_required(VERSION 3.28)
project(ac-internal VERSION 3.1 LANGUAGES C CXX ASM)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)

include(GNUInstallDirs)
include(CTest)
include(FetchContent)
set(OpenGL_GL_PREFERENCE GLVND)
find_package(OpenGL REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2>=2.0.18)

FetchContent_Declare(imgui GIT_REPOSITORY https://github.com/ocornut/imgui
                     GIT_TAG f1cc2ae15e53a861a874c3034aae6798fde194ab) # v1.92.9b
FetchContent_MakeAvailable(imgui)
add_library(imgui STATIC
  ${imgui_SOURCE_DIR}/imgui.cpp ${imgui_SOURCE_DIR}/imgui_draw.cpp ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${imgui_SOURCE_DIR}/imgui_widgets.cpp ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl2.cpp)
target_include_directories(imgui SYSTEM PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
target_link_libraries(imgui PUBLIC OpenGL::GL)

add_library(core STATIC src/game.cpp src/symbols.cpp)
target_include_directories(core PUBLIC src)
target_compile_options(core PUBLIC -Wall -Wextra -Wpedantic -Wshadow)

set(FONT ${PROJECT_SOURCE_DIR}/data/NotoSans-Medium-Latin.ttf)
set_source_files_properties(src/font.S PROPERTIES COMPILE_DEFINITIONS "AC_FONT=\"${FONT}\"" OBJECT_DEPENDS ${FONT})

add_library(ac-internal MODULE src/hooks.cpp src/menu.cpp src/visuals.cpp src/font.S)
target_link_libraries(ac-internal PRIVATE core imgui PkgConfig::SDL2 ${CMAKE_DL_LIBS})
target_compile_definitions(ac-internal PRIVATE AC_VERSION="${PROJECT_VERSION}")
set_target_properties(ac-internal PROPERTIES PREFIX "" LINK_OPTIONS "-Wl,--no-undefined")

# The starter exists twice: one runs from the build folder, one is installed.
set(AC_LIBRARY $<TARGET_FILE:ac-internal>)
configure_file(data/ac-internal.in build.in @ONLY)
file(GENERATE OUTPUT ac-internal INPUT ${CMAKE_CURRENT_BINARY_DIR}/build.in USE_SOURCE_PERMISSIONS)
set(AC_LIBRARY ${CMAKE_INSTALL_FULL_LIBDIR}/ac-internal.so)
configure_file(data/ac-internal.in install/ac-internal @ONLY)
install(TARGETS ac-internal LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/install/ac-internal TYPE BIN)

if(BUILD_TESTING)
  add_executable(layout_test tests/layout_test.cpp)
  target_link_libraries(layout_test PRIVATE core)
  add_test(NAME layout COMMAND layout_test)

  add_executable(game_test tests/game_test.cpp)
  target_link_libraries(game_test PRIVATE core)
  add_test(NAME game COMMAND game_test)
endif()
