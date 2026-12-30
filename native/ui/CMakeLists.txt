find_package(Qt6 REQUIRED COMPONENTS Widgets Network)

add_library(deck-ui STATIC)
target_sources(
    deck-ui
    PRIVATE
    mainwindow.hpp
    mainwindow.cpp
    traycontroller.hpp
    traycontroller.cpp
    captureselector.hpp
    captureselector.cpp
    capturesourcepicker.hpp
    capturesourcepicker.cpp
    drawingcanvas.hpp
    drawingcanvas.cpp
    imageeditordialog.hpp
    imageeditordialog.cpp
    bugdialog.hpp
    bugdialog.cpp
    reviewwindow.hpp
    reviewwindow.cpp
    diagnosticsdialog.hpp
    diagnosticsdialog.cpp
    projecteditordialog.hpp
    projecteditordialog.cpp
    projectmanagerdialog.hpp
    projectmanagerdialog.cpp
    speechsettingswidget.hpp
    speechsettingswidget.cpp
)
target_include_directories(deck-ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(deck-ui PUBLIC deck-core deck-ipc deck-cli deck-capture deck-audio Qt6::Widgets Qt6::Network)
if(MSVC)
    target_compile_options(deck-ui PRIVATE /W4 /permissive- /bigobj)
endif()
