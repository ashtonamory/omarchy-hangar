cmake_minimum_required(VERSION 3.21)
project(hangar-remote LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 Test)

# Everything but main.cpp, shared by the app and the tests.
file(GLOB core_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM core_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(remote_core STATIC ${core_sources})
target_include_directories(remote_core PUBLIC src)
target_link_libraries(remote_core PUBLIC Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2)
target_compile_options(remote_core PUBLIC -Wall -Wextra)

add_executable(hangar-remote src/main.cpp src/resources.qrc)
target_link_libraries(hangar-remote PRIVATE remote_core)

enable_testing()
add_executable(remote_tests tests/remote_tests.cpp src/resources.qrc)
target_link_libraries(remote_tests PRIVATE remote_core Qt6::Test)
add_test(NAME remote_tests COMMAND remote_tests)
set_tests_properties(remote_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

include(GNUInstallDirs)
install(TARGETS hangar-remote RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/hangar-remote.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/hangar-remote.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
