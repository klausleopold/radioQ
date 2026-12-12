cmake_minimum_required(VERSION 3.21)
project(radioq LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 Multimedia Test)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  find_package(Qt6 REQUIRED COMPONENTS DBus)
endif()

# Everything but main.cpp, shared by the app and the tests, so each source
# compiles once and a new file in src/ needs no line here.
file(GLOB radioq_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM radioq_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
  list(REMOVE_ITEM radioq_sources ${CMAKE_SOURCE_DIR}/src/mpris.cpp ${CMAKE_SOURCE_DIR}/src/mpris.h)
endif()
add_library(radioq_core STATIC ${radioq_sources})
target_include_directories(radioq_core PUBLIC src)
target_link_libraries(radioq_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Multimedia)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  target_link_libraries(radioq_core PUBLIC Qt6::DBus)
endif()
target_compile_options(radioq_core PUBLIC -Wall -Wextra)

add_executable(radioq src/main.cpp src/resources.qrc)
target_link_libraries(radioq PRIVATE radioq_core)

# The tests load the real Main.qml, so they carry the resources too.
enable_testing()
add_executable(radioq_tests tests/radioq_tests.cpp src/resources.qrc)
target_link_libraries(radioq_tests PRIVATE radioq_core Qt6::Test)
add_test(NAME radioq_tests COMMAND radioq_tests)
set_tests_properties(radioq_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
add_executable(radioq_nowplaying_tests tests/nowplaying_tests.cpp)
target_link_libraries(radioq_nowplaying_tests PRIVATE radioq_core Qt6::Test)
add_test(NAME radioq_nowplaying_tests COMMAND radioq_nowplaying_tests)
set_tests_properties(radioq_nowplaying_tests PROPERTIES TIMEOUT 30)
# Test the public D-Bus protocol without exporting a player on the desktop bus.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  find_program(DBUS_RUN_SESSION dbus-run-session REQUIRED)
  add_executable(radioq_mpris_tests tests/mpris_tests.cpp)
  target_link_libraries(radioq_mpris_tests PRIVATE radioq_core Qt6::Test)
  add_test(NAME radioq_mpris_tests COMMAND "${DBUS_RUN_SESSION}" -- $<TARGET_FILE:radioq_mpris_tests>)
  set_tests_properties(radioq_mpris_tests PROPERTIES TIMEOUT 30)
  add_test(NAME radioq_cli_integration COMMAND "${DBUS_RUN_SESSION}" -- bash "${CMAKE_CURRENT_SOURCE_DIR}/tests/cli_integration.sh" $<TARGET_FILE:radioq>)
  set_tests_properties(radioq_cli_integration PROPERTIES TIMEOUT 40)
endif()

# `cmake --install build --prefix ~/.local` puts the app in the launcher
# before it is packaged; a package installs the same files under /usr.
include(GNUInstallDirs)
install(TARGETS radioq RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/radioq.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
# Preserve desktop-managed icon symlinks, including Omarchy's themed icons.
configure_file(cmake/InstallIcon.cmake.in InstallIcon.cmake @ONLY)
install(SCRIPT "${CMAKE_CURRENT_BINARY_DIR}/InstallIcon.cmake")
add_test(NAME radioq_install_icon COMMAND "${CMAKE_COMMAND}"
  "-DINSTALL_SCRIPT=${CMAKE_CURRENT_BINARY_DIR}/InstallIcon.cmake"
  "-DTEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/icon-install-test"
  "-DSOURCE_ICON=${CMAKE_CURRENT_SOURCE_DIR}/share/radioq.svg"
  -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/TestInstallIcon.cmake")
install(FILES LICENSE packaging/LICENSE-Lucide packaging/LICENSE-CLDR DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/radioq)
