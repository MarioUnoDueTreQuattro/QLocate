cmake_minimum_required(VERSION 3.19)
project(QLocate LANGUAGES CXX)
set(APP_VERSION "1.0.4")
configure_file(version.h.in version.h @ONLY)
set(CMAKE_INCLUDE_CURRENT_DIR ON)
# include_directories(${CMAKE_CURRENT_BINARY_DIR})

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
    models/fileitem.h
    models/columnindex.h
    models/searchresultsmodel.h models/searchresultsmodel.cpp
    models/fileitemdelegate.h models/fileitemdelegate.cpp
    models/searchresultsproxymodel.h models/searchresultsproxymodel.cpp
    dialogs/about.ui dialogs/about.h dialogs/about.cpp
    version.h.in
    dialogs/settings_dialog.ui dialogs/settings_dialog.h dialogs/settings_dialog.cpp
    core/locaterunner.h core/locaterunner.cpp
    core/csvexporter.h core/csvexporter.cpp
    dialogs/historyeditordialog.h dialogs/historyeditordialog.cpp dialogs/historyeditordialog.ui
    widgets/combohistoryfilter.h
    widgets/autowidthcombobox.h widgets/autowidthcombobox.cpp
)
target_include_directories(QLocate PRIVATE
    # ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/widgets
    ${CMAKE_CURRENT_SOURCE_DIR}/models
    ${CMAKE_CURRENT_SOURCE_DIR}/core
    ${CMAKE_CURRENT_SOURCE_DIR}/dialogs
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