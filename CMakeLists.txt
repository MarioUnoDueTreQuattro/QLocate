cmake_minimum_required(VERSION 3.19)
project(QLocate LANGUAGES CXX)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets DBus)

qt_standard_project_setup()

qt_add_executable(QLocate
    WIN32 MACOSX_BUNDLE
    main.cpp
    mainwindow.cpp
    mainwindow.h
    mainwindow.ui
    columnindex.h
    searchresultsmodel.h searchresultsmodel.cpp
    searchproxymodel.h searchproxymodel.cpp
    fileitemdelegate.h fileitemdelegate.cpp
    locaterunner.h locaterunner.cpp
    fileitem.h
)

target_link_libraries(QLocate PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::DBus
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
