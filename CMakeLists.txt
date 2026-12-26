cmake_minimum_required(VERSION 3.20)
project(wattling LANGUAGES C CXX VERSION 0.2.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(ECM REQUIRED NO_MODULE)
list(APPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH})
find_package(Qt6 6.5 REQUIRED COMPONENTS Core DBus Gui Qml Quick ShaderTools Test)
find_package(KF6I18n REQUIRED)
find_package(KF6Screen REQUIRED)
find_package(LayerShellQt REQUIRED)
find_package(PlasmaWaylandProtocols REQUIRED)
find_package(Wayland REQUIRED COMPONENTS Client)
find_package(WaylandScanner REQUIRED)
include(GNUInstallDirs)

add_compile_definitions(QT_NO_CAST_FROM_ASCII QT_NO_KEYWORDS WATTLING_VERSION="${PROJECT_VERSION}")

add_library(wattlingcore STATIC src/charge.cpp src/charge.h src/hardware.cpp src/hardware.h)
target_include_directories(wattlingcore PUBLIC src)
target_link_libraries(wattlingcore PUBLIC Qt6::Core)

ecm_add_wayland_client_protocol(proto PROTOCOL ${PLASMA_WAYLAND_PROTOCOLS_DIR}/kde-lockscreen-overlay-v1.xml
                                BASENAME kde-lockscreen-overlay-v1)
add_executable(wattling src/main.cpp src/screen.cpp src/screen.h src/lockscreen.cpp src/lockscreen.h ${proto})
target_include_directories(wattling PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
qt_add_resources(wattling qml PREFIX / FILES qml/Main.qml qml/Gauge.qml qml/Penguin.qml qml/Details.qml)
qt_add_shaders(wattling shaders PREFIX / FILES qml/gauge.frag qml/sky.frag)
target_link_libraries(wattling PRIVATE wattlingcore Qt6::DBus Qt6::Gui Qt6::Qml Qt6::Quick KF6::I18n KF6::I18nQml
                      KF6::ScreenDpms LayerShellQt::Interface Wayland::Client)
install(TARGETS wattling DESTINATION ${CMAKE_INSTALL_BINDIR})

configure_file(data/wattling.service.in wattling.service @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/wattling.service DESTINATION ${CMAKE_INSTALL_PREFIX}/lib/systemd/user)
install(FILES data/70-wattling.rules DESTINATION ${CMAKE_INSTALL_PREFIX}/lib/udev/rules.d)
configure_file(data/io.github.masterxq.Wattling.desktop.in io.github.masterxq.Wattling.desktop @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/io.github.masterxq.Wattling.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/io.github.masterxq.Wattling.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)

# An example only: the values of a phone come with the package of that phone
install(FILES data/device.ini DESTINATION ${CMAKE_INSTALL_DOCDIR}/examples)

ki18n_install(po)

enable_testing()
add_executable(wattling-test tests/test.cpp)
target_compile_definitions(wattling-test PRIVATE SOURCE_DIR="${CMAKE_SOURCE_DIR}")
target_link_libraries(wattling-test PRIVATE wattlingcore Qt6::Test)
add_test(NAME wattling-test COMMAND wattling-test)
