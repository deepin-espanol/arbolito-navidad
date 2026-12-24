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

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Svg Multimedia LinguistTools)
find_package(Dtk6 REQUIRED COMPONENTS Core Gui Widget)

add_executable(arbolito-navidad
    src/main.cpp
    src/treesettings.h src/treesettings.cpp
    src/treewidget.h src/treewidget.cpp
    src/settingsdialog.h src/settingsdialog.cpp
    src/snowoverlay.h src/snowoverlay.cpp
    src/autostart.h src/autostart.cpp
    src/season.h src/season.cpp
    src/fireworks.h src/fireworks.cpp
    src/musicbox.h src/musicbox.cpp
    src/postcard.h src/postcard.cpp
)

# Icono de la aplicación embebido (ventana, diálogos y Acerca de).
qt_add_resources(arbolito-navidad "icono"
    PREFIX "/"
    BASE data
    FILES data/arbolito-navidad.svg
)

target_compile_definitions(arbolito-navidad PRIVATE APP_VERSION="${APP_VERSION}")

target_link_libraries(arbolito-navidad PRIVATE
    Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Svg Qt6::Multimedia
    Dtk6::Core Dtk6::Gui Dtk6::Widget
)

# Compila los .ts y los embebe como recursos en :/translations (ver main.cpp).
# El español es el idioma original del código.
# IMMEDIATE_CALL: la llamada diferida pierde las comillas con rutas con espacios.
qt_add_translations(arbolito-navidad
    IMMEDIATE_CALL
    TS_FILES
        translations/arbolito-navidad_es.ts
        translations/arbolito-navidad_en.ts
        translations/arbolito-navidad_zh_CN.ts
        translations/arbolito-navidad_pt.ts
        translations/arbolito-navidad_it.ts
        translations/arbolito-navidad_fr.ts
    QM_FILES_OUTPUT_VARIABLE APP_QM_FILES
)
# Embebidas en :/translations (las usa la app) …
qt_add_resources(arbolito-navidad "traducciones"
    PREFIX "/translations"
    BASE ${CMAKE_CURRENT_BINARY_DIR}
    FILES ${APP_QM_FILES}
)
# … y también instaladas, porque DTK las busca en share/<app>/translations y, si no
# encuentra la del idioma del sistema, avisa al arrancar (también en español).
install(FILES ${APP_QM_FILES} DESTINATION ${CMAKE_INSTALL_DATADIR}/arbolito-navidad/translations)

# Pruebas (ctest). dh_auto_test las ejecuta al compilar el paquete; se pueden
# omitir con DEB_BUILD_OPTIONS=nocheck o -DBUILD_TESTING=OFF.
option(BUILD_TESTING "Compilar las pruebas" ON)
if(BUILD_TESTING)
    enable_testing()
    find_package(Qt6 REQUIRED COMPONENTS Test)
    foreach(test season settings musicbox)
        add_executable(tst_${test} tests/tst_${test}.cpp)
        target_include_directories(tst_${test} PRIVATE src)
        target_link_libraries(tst_${test} PRIVATE Qt6::Core Qt6::Gui Qt6::Test)
        add_test(NAME ${test} COMMAND tst_${test})
    endforeach()
    target_sources(tst_season PRIVATE src/season.cpp)
    target_sources(tst_settings PRIVATE src/treesettings.cpp src/autostart.cpp)
    target_sources(tst_musicbox PRIVATE src/musicbox.cpp)
    target_link_libraries(tst_musicbox PRIVATE Qt6::Multimedia)
    # Las pruebas no deben tocar la configuración real del usuario
    set_tests_properties(settings PROPERTIES ENVIRONMENT
        "XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/test-config;XDG_DATA_HOME=${CMAKE_CURRENT_BINARY_DIR}/test-data")
endif()

install(TARGETS arbolito-navidad RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES arbolito-navidad.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/arbolito-navidad.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES data/org.deepinenespanol.arbolito-navidad.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
