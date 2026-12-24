cmake_minimum_required(VERSION 3.16)
project(arbolito-navidad LANGUAGES CXX)

include(GNUInstallDirs)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

# La versión es la fecha (año.mes.día) de la primera entrada de debian/changelog;
# el CI la actualiza antes de compilar, así la app y el .deb siempre coinciden.
set(APP_VERSION "dev")
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/debian/changelog")
    file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/debian/changelog" _first LIMIT_COUNT 1)
    if(_first MATCHES "\\(([0-9]+:)?([^)-]+)")
        set(APP_VERSION "${CMAKE_MATCH_2}")
    endif()
endif()
message(STATUS "Versión de arbolito-navidad: ${APP_VERSION}")

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Svg LinguistTools)
find_package(Dtk6 REQUIRED COMPONENTS Core Gui Widget)

add_executable(arbolito-navidad
    src/main.cpp
    src/treesettings.h src/treesettings.cpp
    src/treewidget.h src/treewidget.cpp
    src/settingsdialog.h src/settingsdialog.cpp
    src/snowoverlay.h src/snowoverlay.cpp
    src/autostart.h src/autostart.cpp
    src/season.h src/season.cpp
)

# Icono de la aplicación embebido (ventana, diálogos y Acerca de).
qt_add_resources(arbolito-navidad "icono"
    PREFIX "/"
    BASE data
    FILES data/arbolito-navidad.svg
)

target_compile_definitions(arbolito-navidad PRIVATE APP_VERSION="${APP_VERSION}")

target_link_libraries(arbolito-navidad PRIVATE
    Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Svg
    Dtk6::Core Dtk6::Gui Dtk6::Widget
)

# Compila los .ts y los embebe como recursos en :/translations (ver main.cpp).
# El español es el idioma original del código.
# IMMEDIATE_CALL: la llamada diferida pierde las comillas con rutas con espacios.
qt_add_translations(arbolito-navidad
    IMMEDIATE_CALL
    TS_FILES
        translations/arbolito-navidad_en.ts
        translations/arbolito-navidad_zh_CN.ts
        translations/arbolito-navidad_pt.ts
        translations/arbolito-navidad_it.ts
        translations/arbolito-navidad_fr.ts
    RESOURCE_PREFIX "/translations"
)

install(TARGETS arbolito-navidad RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES arbolito-navidad.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/arbolito-navidad.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
