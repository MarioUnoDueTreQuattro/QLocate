cmake_minimum_required(VERSION 3.19)
project(QLocate LANGUAGES CXX)
set(APP_VERSION "1.0.3")
configure_file(version.h.in version.h @ONLY)
include_directories(${CMAKE_CURRENT_BINARY_DIR})

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets DBus)

# 1. Cerca il singolo componente KF6KIO
find_package(KF6KIO REQUIRED)

qt_standard_project_setup()

qt_add_executable(QLocate
    WIN32 MACOSX_BUNDLE
    main.cpp
    mainwindow.cpp
    mainwindow.h
    mainwindow.ui
    columnindex.h
    searchresultsmodel.h searchresultsmodel.cpp
    fileitemdelegate.h fileitemdelegate.cpp
    locaterunner.h locaterunner.cpp
    fileitem.h
    searchresultsproxymodel.h searchresultsproxymodel.cpp
    about.ui
    about.h
    about.cpp
    version.h.in
    settings_dialog.ui
    settings_dialog.h
    settings_dialog.cpp
    csvexporter.h csvexporter.cpp
    historyeditordialog.h historyeditordialog.cpp historyeditordialog.ui
    combohistoryfilter.h
)

target_link_libraries(QLocate PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::DBus
    # 2. Collega il target KF6::KIOWidgets
    KF6::KIOWidgets
)

install(TARGETS QLocate
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET QLocate
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})