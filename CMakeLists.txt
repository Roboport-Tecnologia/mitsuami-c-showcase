# mitsuami's showcase in C: every example page in one window, on
# libmitsuami. Builds libmitsuami from a checkout beside this one unless
# MITSUAMI_SOURCE_DIR says where.
cmake_minimum_required(VERSION 3.21)
project(mitsuami_c_showcase LANGUAGES C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(MITSUAMI_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../libmitsuami" CACHE PATH "A libmitsuami checkout")
# GTK alone on Linux, as the Rust showcase: libmitsuami's own default has
# Kirigami too, and the pages are compiled for one toolkit.
if(UNIX AND NOT APPLE AND NOT MITSUAMI_KDE AND "${MITSUAMI_TOOLKIT}" STREQUAL "")
  set(MITSUAMI_TOOLKIT gtk)
endif()
add_subdirectory("${MITSUAMI_SOURCE_DIR}" libmitsuami)

file(GLOB PAGES CONFIGURE_DEPENDS src/pages/*.c)
add_executable(showcase src/main.c src/ui.c src/paths.c src/assets.c src/locales.c ${PAGES})
target_include_directories(showcase PRIVATE src)
target_link_libraries(showcase PRIVATE mitsuami::mitsuami)
# Its icon names are Breeze's on Qt.
if(MITSUAMI_KDE)
  target_compile_definitions(showcase PRIVATE SHOWCASE_KDE)
endif()
# The Button page's native tweak: GTK's function, looked up in the
# process, and the Objective-C runtime on macOS.
target_link_libraries(showcase PRIVATE ${CMAKE_DL_LIBS})
if(APPLE)
  target_link_libraries(showcase PRIVATE objc)
endif()
if(WIN32)
  # No console window outside Debug builds, as the Rust showcase's release
  # builds. Its entry point stays main.
  if(MSVC)
    target_link_options(showcase PRIVATE $<$<NOT:$<CONFIG:Debug>>:/SUBSYSTEM:WINDOWS>
      $<$<NOT:$<CONFIG:Debug>>:/ENTRY:mainCRTStartup>)
  else()
    target_link_options(showcase PRIVATE $<$<NOT:$<CONFIG:Debug>>:-mwindows>)
  endif()
  # The Trash page deletes for good, where a disk has no trash, through the
  # shell.
  target_link_libraries(showcase PRIVATE shell32)
endif()
if(UNIX)
  # sin and sqrt, for pixels the pages draw.
  target_link_libraries(showcase PRIVATE m)
endif()
# The GPU surface page draws with OpenGL: through WGL on Windows, an
# NSOpenGLContext on macOS (its functions found in the process), and EGL
# and OpenGL ES on Wayland or X11.
if(WIN32)
  target_link_libraries(showcase PRIVATE opengl32 gdi32)
elseif(APPLE)
  target_link_libraries(showcase PRIVATE "-framework OpenGL")
endif()
if(UNIX AND NOT APPLE)
  find_package(PkgConfig)
  if(PKG_CONFIG_FOUND)
    pkg_check_modules(SHOWCASE_EGL IMPORTED_TARGET egl glesv2 wayland-egl x11)
  endif()
  find_package(Threads)
  if(SHOWCASE_EGL_FOUND AND Threads_FOUND)
    target_compile_definitions(showcase PRIVATE SHOWCASE_EGL)
    target_link_libraries(showcase PRIVATE PkgConfig::SHOWCASE_EGL Threads::Threads)
  endif()
endif()
if(MSVC)
  target_compile_options(showcase PRIVATE /W4)
else()
  target_compile_options(showcase PRIVATE -Wall -Wextra -pedantic)
endif()
mitsuami_copy_runtime(showcase)

# Every page builds: on Linux with GTK's Broadway server, `ctest`.
find_program(BROADWAYD gtk4-broadwayd)
if(MITSUAMI_KDE AND UNIX AND NOT APPLE)
  # Qt's offscreen platform needs no display.
  enable_testing()
  add_test(NAME pages COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/scripts/check-pages.sh" --qt "$<TARGET_FILE:showcase>")
elseif(BROADWAYD AND NOT APPLE AND NOT WIN32)
  enable_testing()
  add_test(NAME pages COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/scripts/check-pages.sh" "$<TARGET_FILE:showcase>")
endif()
