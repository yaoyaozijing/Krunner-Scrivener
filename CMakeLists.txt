cmake_minimum_required(VERSION 3.21)
project(scrivener_search_plugin VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

find_package(ECM 6.0 REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH} ${CMAKE_MODULE_PATH})
include(KDEInstallDirs)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Widgets)
find_package(KF6 6.0 REQUIRED COMPONENTS CoreAddons I18n Runner KCMUtils)

# Use Qt's standard plugin tree so QCoreApplication can discover the runner
# when QT_PLUGIN_PATH includes ~/.local/lib/qt6/plugins.
set(KDE_INSTALL_PLUGINDIR "lib/qt6/plugins")

kcoreaddons_add_plugin(scrivener_runner
    SOURCES src/krunnerplugin.cpp
    INSTALL_NAMESPACE "kf6/krunner"
)

target_link_libraries(scrivener_runner PRIVATE
    Qt6::Core
    KF6::CoreAddons
    KF6::I18n
    KF6::Runner
)

target_compile_options(scrivener_runner PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic>
)

# Settings dialog: the "X-KDE-ConfigModule" entry in src/scrivener-runner.json
# points at this KCM, which makes System Settings -> Search -> Plasma Search
# show a configure button next to the runner.
kcoreaddons_add_plugin(kcm_krunner_scrivener
    SOURCES src/kcm_scrivener.cpp
    INSTALL_NAMESPACE "kf6/krunner/kcms"
)

target_link_libraries(kcm_krunner_scrivener PRIVATE
    Qt6::Core
    Qt6::Widgets
    KF6::CoreAddons
    KF6::I18n
    KF6::KCMUtils
)

target_compile_options(kcm_krunner_scrivener PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic>
)

# Both plugins share one gettext domain. Strings in the source are English
# (the default); translations live in po/<lang>/scrivener_search.po.
foreach(_target scrivener_runner kcm_krunner_scrivener)
    target_compile_definitions(${_target} PRIVATE TRANSLATION_DOMAIN="scrivener_search")
endforeach()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/po")
    ki18n_install(po)
endif()

install(FILES config/config.json
    DESTINATION "share/scrivener-search-plugin"
)
