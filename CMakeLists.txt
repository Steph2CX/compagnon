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

if(APPLE)
  enable_language(OBJCXX)
  set(MACOSX_BUNDLE_ICON_FILE compagnon.icns)
  set(ICNS ${CMAKE_CURRENT_SOURCE_DIR}/data/compagnon.icns)
  set_source_files_properties(${ICNS} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
  add_executable(compagnon MACOSX_BUNDLE compagnon.cpp compagnon_mac.mm ${ICNS})
  set_target_properties(compagnon PROPERTIES
    OUTPUT_NAME Compagnon
    MACOSX_BUNDLE_BUNDLE_NAME Compagnon
    MACOSX_BUNDLE_GUI_IDENTIFIER io.github.steph2cx.compagnon
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION})
  target_link_libraries(compagnon PRIVATE Qt6::Widgets Qt6::DBus "-framework AppKit")
else()
  add_executable(compagnon compagnon.cpp)
  target_link_libraries(compagnon PRIVATE Qt6::Widgets Qt6::DBus)
  # Binaire plus petit : on retire les symboles de debug en Release.
  target_link_options(compagnon PRIVATE $<$<CONFIG:Release>:-s>)
endif()

# Installation : programme, icône et entrée dans le menu (catégorie Jeux).
configure_file(data/compagnon.desktop.in compagnon.desktop @ONLY)
install(TARGETS compagnon RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} BUNDLE DESTINATION .)
install(FILES data/compagnon.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/compagnon.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
