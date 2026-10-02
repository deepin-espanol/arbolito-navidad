cmake_minimum_required(VERSION 3.16)
project(arbolito-navidad VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Svg)
find_package(Dtk6 REQUIRED COMPONENTS Core Gui Widget)

add_executable(arbolito-navidad
    src/main.cpp
    src/treesettings.h src/treesettings.cpp
    src/treewidget.h src/treewidget.cpp
    src/settingsdialog.h src/settingsdialog.cpp
    src/snowoverlay.h src/snowoverlay.cpp
)

target_link_libraries(arbolito-navidad PRIVATE
    Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Svg
    Dtk6::Core Dtk6::Gui Dtk6::Widget
)

install(TARGETS arbolito-navidad RUNTIME DESTINATION bin)
install(FILES arbolito-navidad.desktop DESTINATION share/applications)
