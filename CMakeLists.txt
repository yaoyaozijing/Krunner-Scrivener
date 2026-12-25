cmake_minimum_required(VERSION 3.21)
project(scrivener_search_plugin VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
option(BUILD_TESTING "Build the unit tests" OFF)
option(BUILD_APPLET "Build the Plasma widget" ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

find_package(ECM 6.0 REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH} ${CMAKE_MODULE_PATH})
include(KDEInstallDirs)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets)
find_package(KF6 6.0 REQUIRED COMPONENTS CoreAddons I18n KIO Runner KCMUtils)
if(BUILD_APPLET)
    find_package(Qt6 6.4 REQUIRED COMPONENTS Concurrent Qml)
    find_package(Plasma 6.0 REQUIRED)
    include(ECMQmlModule)
endif()

# Finding and opening projects, shared by the runner and the widget.
set(SEARCH_SOURCES
    src/configfile.cpp
    src/launcher.cpp
    src/projectactions.cpp
    src/projects.cpp
    src/winesupport.cpp
)

# Plugins are installed into the system Qt plugin tree (KDEInstallDirs picks the
# right location, e.g. /usr/lib/qt6/plugins on Arch), which Qt searches by default.
# No QT_PLUGIN_PATH or login-time environment script is needed.

kcoreaddons_add_plugin(scrivener_runner
    SOURCES src/krunnerplugin.cpp ${SEARCH_SOURCES}
    INSTALL_NAMESPACE "kf6/krunner"
)

target_link_libraries(scrivener_runner PRIVATE
    Qt6::Core
    Qt6::Gui
    KF6::CoreAddons
    KF6::I18n
    KF6::KIOGui
    KF6::Runner
)

target_compile_options(scrivener_runner PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic>
)

# Settings dialog: the "X-KDE-ConfigModule" entry in src/scrivener-runner.json
# points at this KCM, which makes System Settings -> Search -> Plasma Search
# show a configure button next to the runner.
kcoreaddons_add_plugin(kcm_krunner_scrivener
    SOURCES src/kcm_scrivener.cpp src/configfile.cpp src/winesupport.cpp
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

# Plasma widget: a QML module with the project list and the widget package itself.
if(BUILD_APPLET)
    set(APPLET_ID io.github.yaoyaozijing.scrivenerprojects)
    ecm_add_qml_module(scrivenerprojectsplugin URI ${APPLET_ID} VERSION 1.0 GENERATE_PLUGIN_SOURCE)
    target_sources(scrivenerprojectsplugin PRIVATE
        src/projectmodel.cpp src/projectmodel.h
        src/searchconfig.cpp src/searchconfig.h
        ${SEARCH_SOURCES})
    target_include_directories(scrivenerprojectsplugin PRIVATE src)
    target_link_libraries(scrivenerprojectsplugin PRIVATE
        Qt6::Concurrent
        Qt6::Gui
        Qt6::Qml
        KF6::KIOGui
    )
    ecm_finalize_qml_module(scrivenerprojectsplugin DESTINATION ${KDE_INSTALL_QMLDIR})
    plasma_install_package(applet/package ${APPLET_ID})
endif()

# Both plugins share one gettext domain. Strings in the source are English
# (the default); translations live in po/<lang>/scrivener_search.po.
# The widget has its own domain, as Plasma expects.
foreach(_target scrivener_runner kcm_krunner_scrivener)
    target_compile_definitions(${_target} PRIVATE TRANSLATION_DOMAIN="scrivener_search")
endforeach()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/po")
    ki18n_install(po)
endif()

# Default configuration, shipped as a reference copy. The plugin itself reads and
# writes the per-user file ~/.config/scrivener-runner/config.json.
install(FILES config/config.json
    DESTINATION "${KDE_INSTALL_DATADIR}/scrivener-search-plugin"
)


# Unit tests: cmake -DBUILD_TESTING=ON, then run ctest.
if(BUILD_TESTING)
    enable_testing()
    find_package(Qt6 6.4 REQUIRED COMPONENTS Concurrent Qml Test)
    add_executable(launchertest tests/launchertest.cpp src/launcher.cpp src/winesupport.cpp)
    target_include_directories(launchertest PRIVATE src)
    target_link_libraries(launchertest PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME launchertest COMMAND launchertest)

    add_executable(projectstest tests/projectstest.cpp src/projectmodel.cpp src/projectmodel.h
                                src/searchconfig.cpp src/searchconfig.h ${SEARCH_SOURCES})
    target_include_directories(projectstest PRIVATE src)
    target_link_libraries(projectstest PRIVATE Qt6::Concurrent Qt6::Gui Qt6::Qml Qt6::Test KF6::KIOGui)
    add_test(NAME projectstest COMMAND projectstest)
endif()
