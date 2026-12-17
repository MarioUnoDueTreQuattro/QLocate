cmake_minimum_required(VERSION 3.19)
project(QLocate LANGUAGES CXX)
set(APP_VERSION "1.0.11")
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
    core/ToolTipBlocker.h
    core/filemetadataworker.h core/filemetadataworker.cpp
)
target_include_directories(QLocate PRIVATE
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

include(GNUInstallDirs)

install(TARGETS QLocate
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)
install(FILES data/QLocate.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/QLocate.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)

if(WIN32 OR APPLE)
    qt_generate_deploy_app_script(
        TARGET QLocate
        OUTPUT_SCRIPT deploy_script
        NO_UNSUPPORTED_PLATFORM_ERROR
    )
    install(SCRIPT ${deploy_script})
endif()

# --- Configurazione CPack per generare l'RPM ---
set(CPACK_PACKAGE_NAME "qlocate")
set(CPACK_PACKAGE_VERSION ${APP_VERSION})
set(CPACK_PACKAGE_VENDOR "MarioUnoDueTreQuattro")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Fast Qt6 / KDE Frameworks 6 graphical front-end for plocate")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/MarioUnoDueTreQuattro/QLocate")
set(CPACK_PACKAGE_CONTACT "MarioUnoDueTreQuattro <noreply@github.com>")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
set(CPACK_RESOURCE_FILE_README "${CMAKE_CURRENT_SOURCE_DIR}/README.md")

# Genera pacchetto RPM con prefix /usr
set(CPACK_GENERATOR "RPM")
set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")
set(CPACK_RPM_PACKAGE_LICENSE "GPL-3.0-or-later")
set(CPACK_RPM_PACKAGE_GROUP "System/Filesystems")

# Dipendenze runtime: le librerie Qt6/KF6 vengono rilevate in automatico da rpmbuild,
# aggiungiamo esplicitamente plocate che viene invocato come processo esterno
set(CPACK_RPM_PACKAGE_REQUIRES "plocate")

# Evita conflitti di proprietà sulle directory di sistema standard (/usr, /usr/bin)
set(CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION
    "/usr"
    "/usr/bin"
    "/usr/share"
    "/usr/share/applications"
    "/usr/share/icons"
    "/usr/share/icons/hicolor"
    "/usr/share/icons/hicolor/scalable"
    "/usr/share/icons/hicolor/scalable/apps"
)
set(CPACK_RPM_PACKAGE_RELEASE "1.opensuse.tumbleweed")
set(CPACK_RPM_FILE_NAME "${CPACK_PACKAGE_NAME}-${CPACK_PACKAGE_VERSION}-1.opensuse.tumbleweed.${CMAKE_SYSTEM_PROCESSOR}.rpm")

include(CPack)
