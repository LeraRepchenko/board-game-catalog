cmake_minimum_required(VERSION 3.21)

project(BoardGameCatalog VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.3 REQUIRED COMPONENTS Core Gui Widgets Sql Network)
qt_standard_project_setup()

qt_add_executable(BoardGameCatalog
    main.cpp
    mainwindow.cpp
    mainwindow.h
    gamedelegate.cpp
    gamedelegate.h
    game.h
    gamerepository.cpp
    gamerepository.h
    catalogio.cpp
    catalogio.h
    gameimportworker.cpp
    gameimportworker.h
    statswidget.cpp
    statswidget.h
    digitfilter.cpp
    digitfilter.h
    hotkeyfilter.cpp
    hotkeyfilter.h
    spinnerwidget.cpp
    spinnerwidget.h
    notificationwidget.cpp
    notificationwidget.h
    logger.cpp
    logger.h
    platformservices.cpp
    platformservices.h
    weatherclient.cpp
    weatherclient.h
    weatherdata.cpp
    weatherdata.h
    shareprotocol.cpp
    shareprotocol.h
    gameshare.cpp
    gameshare.h
)

target_link_libraries(BoardGameCatalog PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Sql
    Qt6::Network
)

target_compile_definitions(BoardGameCatalog PRIVATE QT_MESSAGELOGCONTEXT)

set_target_properties(BoardGameCatalog PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
)

install(TARGETS BoardGameCatalog
    BUNDLE DESTINATION .
    RUNTIME DESTINATION bin
)

qt_generate_deploy_app_script(
    TARGET BoardGameCatalog
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
