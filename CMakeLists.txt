cmake_minimum_required(VERSION 3.16)
project(compagnon VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_AUTOMOC ON)  # moc pour la classe du portail (Q_OBJECT)
find_package(Qt6 REQUIRED COMPONENTS Widgets DBus)
include(GNUInstallDirs)

add_executable(compagnon compagnon.cpp)
target_link_libraries(compagnon PRIVATE Qt6::Widgets Qt6::DBus)

# Binaire plus petit : on retire les symboles de debug en Release.
target_link_options(compagnon PRIVATE $<$<CONFIG:Release>:-s>)

# Installation : programme, icône et entrée dans le menu (catégorie Jeux).
configure_file(data/compagnon.desktop.in compagnon.desktop @ONLY)
install(TARGETS compagnon RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES data/compagnon.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/compagnon.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
