add_library(dde-widgets-host SHARED
    widgetshost.h
    widgetshost.cpp
)

target_link_libraries(dde-widgets-host PRIVATE
    Dde::Shell
    Qt6::Core
    Qt6::DBus
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
)

ds_install_package(PACKAGE org.deepin.ds.widgetshost TARGET dde-widgets-host)
