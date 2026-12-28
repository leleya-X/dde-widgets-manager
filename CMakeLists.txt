# SPDX-License-Identifier: GPL-3.0-or-later
# 基于 dde-clipboard 项目裁剪改造：只保留小组件管理器主程序所需的目标
cmake_minimum_required(VERSION 3.16)
project(dde-plugin-manager)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)
if (CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -g -Wall")
endif()

include(GNUInstallDirs)
set(QT_VERSION_MAJOR 6)
set(DTK_VERSION_MAJOR 6)

find_package(PkgConfig REQUIRED)
find_package(Dtk${DTK_VERSION_MAJOR} COMPONENTS Widget Core Tools REQUIRED)
find_package(Qt${QT_VERSION_MAJOR} COMPONENTS Core Gui Widgets DBus WaylandClient Qml Quick REQUIRED)
find_package(DDEShell REQUIRED)
find_package(ECM REQUIRED NO_MODULE)
pkg_check_modules(DFMEXTENSION REQUIRED IMPORTED_TARGET dfm-extension)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH})

include_directories(
    src
    src/displaymanager
    dbus
    ${CMAKE_CURRENT_BINARY_DIR}
)

qt_add_dbus_adaptor(DBUS_INTERFACES ${CMAKE_SOURCE_DIR}/src/org.deepin.dde.PluginManager1.xml src/mainwindow.h MainWindow)
dtk_add_dbus_interface(DBUS_INTERFACES ${CMAKE_SOURCE_DIR}/dbus/org.deepin.dde.Display1.Monitor.xml display1monitorinterface)
dtk_add_dbus_interface(DBUS_INTERFACES ${CMAKE_SOURCE_DIR}/dbus/org.deepin.dde.Display1.xml display1interface)
qt_add_dbus_interface(DBUS_INTERFACES ${CMAKE_SOURCE_DIR}/dbus/org.deepin.dde.daemon.Dock1.xml dock1interface)

aux_source_directory(dbus/types DBUS_TYPES)

add_executable(dde-plugin-manager
    src/main.cpp
    src/mainwindow.cpp
    src/itemwidget.cpp
    src/itemdelegate.cpp
    src/listview.cpp
    src/iconbutton.cpp
    src/tipswidget.cpp
    src/itemdata.cpp
    src/droptarget.cpp
    src/widgetinstance.cpp
    src/plugininstaller.cpp
    src/componentpackage.cpp
    src/widgetconfigdialog.cpp
    src/desktopeditoverlay.cpp
    src/desktopeditconfigpanel.cpp
    src/desktopedittoolbar.cpp
    src/pluginmodel.cpp
    src/displaymanager/displaymanager.cpp
    src/resources.qrc
    ${DBUS_INTERFACES}
    ${DBUS_TYPES}
)

target_link_libraries(dde-plugin-manager PRIVATE
    Dtk${DTK_VERSION_MAJOR}::Widget
    Dtk${DTK_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::Gui
    Qt${QT_VERSION_MAJOR}::DBus
    Qt${QT_VERSION_MAJOR}::WaylandClient
    Dde::Shell
)

add_library(dde-plugin-manager-dfm-extension SHARED
    src/dfmextension.cpp
)
target_link_libraries(dde-plugin-manager-dfm-extension PRIVATE
    Qt${QT_VERSION_MAJOR}::Core
    PkgConfig::DFMEXTENSION
)

install(TARGETS dde-plugin-manager DESTINATION ${CMAKE_INSTALL_BINDIR})
install(TARGETS dde-plugin-manager-dfm-extension
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}/dde-file-manager/plugins/extensions)

add_subdirectory(host)
