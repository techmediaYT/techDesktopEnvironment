cmake_minimum_required(VERSION 3.16)
project(tde-moonlight VERSION 0.1.0 LANGUAGES CXX C)

include(GNUInstallDirs)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

# techBlur is tDE's open Wayland background-blur protocol and compositor
# implementation. The Qt clients use the generated protocol bindings, while
# techCompositor provides the renderer-side implementation in main.c.
option(TDE_LEGACY_BLUR "Also support KWin's legacy org_kde_kwin_blur (Plasma <= 6.6); needs TDE_LEGACY_BLUR=1 at run time too" ON)
option(TDE_ENABLE_BLUR "Enable experimental compositor background blur" ON)

# Real background-luminance sampling for the topbar (see
# src/common/BackgroundSampler.h) -- uses ext-image-copy-capture-v1 /
# ext-image-capture-source-v1, the modern replacement for wlroots' older
# wlr-screencopy-unstable-v1 (which upstream itself now points users
# away from). Sway has supported these since 1.11 (June 2025); on an
# older Sway or a compositor that doesn't implement them at all, this
# stays inactive and TopBar.qml's isDarkBackground keeps its safe
# hardcoded default instead of erroring.
option(TDE_ENABLE_BACKGROUND_SAMPLING "Enable real background sampling for topbar contrast" ON)

# Real running-window tracking for the dock (see
# src/common/ToplevelTracker.h), via KWin's own
# org_kde_plasma_window_management protocol -- NOT the more commonly
# documented wlr-foreign-toplevel-management-v1, which KWin does not
# implement at all (confirmed: a KDE bug report explicitly asking for
# it, and third-party dock projects documenting they had to use this
# KDE-specific protocol instead on Plasma). This means dock's "all
# running apps" feature only works under KWin/Plasma -- on Sway or any
# other wlroots-based compositor, this protocol doesn't exist either,
# and the dock falls back to its prior launched-by-us-only tracking
# (AppModel's m_runningPids) exactly as before.
# KWin-only app-window discovery is disabled by default. The native tDE
# compositor will provide compositor-owned window tracking in a later pass;
# leaving this OFF keeps the standalone build free of Plasma protocol packages.
option(TDE_ENABLE_TOPLEVEL_TRACKING "Enable KWin/Plasma window tracking so externally launched applications appear in the dock" ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 QuickEffects DBus)
find_package(PkgConfig REQUIRED)
pkg_check_modules(WLROOTS REQUIRED IMPORTED_TARGET wlroots-0.19)
pkg_check_modules(WAYLAND_SERVER REQUIRED IMPORTED_TARGET wayland-server)
pkg_check_modules(XKBCOMMON REQUIRED IMPORTED_TARGET xkbcommon)
pkg_check_modules(PIXMAN REQUIRED IMPORTED_TARGET pixman-1)

# QTP0004 (NEW, Qt 6.8+): makes every QML file in a module see every
# other QML file in that same module regardless of which subdirectory
# each one lives in. Without this, a type in one subdirectory
# (qml/decoration/TitleBar.qml, shared by tsettings and about-tde) is
# invisible to a file in a different subdirectory of the same module
# (qml/about/AboutWindow.qml, qml/settings/SettingsWindow.qml)
# unless that file explicitly imports the module by its own URI --
# which doesn't even make sense for a file importing its own module.
# This was the actual cause of "TitleBar is not a type" at runtime
# despite TitleBar.qml being correctly listed in the same
# qt_add_qml_module(...) QML_FILES list. If the installed Qt predates
# 6.8 (no QTP0004 policy exists yet), this call is skipped rather than
# erroring, and TitleBar.qml would need to move into each consuming
# app's own qml/ subdirectory instead as a fallback fix.
if(POLICY QTP0001)
    qt_policy(SET QTP0001 NEW)
endif()
if(POLICY QTP0004)
    qt_policy(SET QTP0004 NEW)
endif()

# LayerShellQt provides the Qt bindings for the wlr-layer-shell Wayland
# protocol -- this is what lets a normal Qt window behave like a real
# desktop panel (pinned to a screen edge, exclusive zone, no decorations,
# always-on-top) instead of a floating app window.
find_package(LayerShellQt REQUIRED)

qt_standard_project_setup()

# -----------------------------------------------------------------------
# Wayland protocol-extension dependencies -- shared setup for techBlur
# (TDE_ENABLE_BLUR) and background sampling (TDE_ENABLE_BACKGROUND_SAMPLING),
# since both need the same Qt6::WaylandClient / GuiPrivate / wayland-client
# pkg-config plumbing and both generate into the same object library (see
# the comment below on why generation happens exactly once).
# -----------------------------------------------------------------------
set(TDE_BLUR_LIBS "")
set(TDE_BACKGROUND_SAMPLING_LIBS "")
set(TDE_TOPLEVEL_TRACKING_LIBS "")
if(TDE_ENABLE_BLUR OR TDE_ENABLE_BACKGROUND_SAMPLING OR TDE_ENABLE_TOPLEVEL_TRACKING)
    find_package(Qt6 REQUIRED COMPONENTS GuiPrivate WaylandClient)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(WaylandClientPC REQUIRED IMPORTED_TARGET wayland-client)

    # Core wl_compositor/wl_region/wl_output bindings come from
    # libwayland's own protocol XML (ships as part of libwayland-dev) --
    # ask pkg-config where it actually installed it.
    pkg_get_variable(WAYLAND_CORE_PROTOCOL_DIR wayland-client pkgdatadir)
    set(WAYLAND_CORE_XML "${WAYLAND_CORE_PROTOCOL_DIR}/wayland.xml")

    # Generated ONCE here rather than separately per-binary -- calling
    # qt6_generate_wayland_protocol_client_sources on two different
    # targets against the same XML files makes them both try to write
    # the same generated file paths into the shared build directory,
    # which CMake rejects as a duplicate custom rule. Each feature's XML
    # is only added to the FILES list when its own option is actually
    # ON, so turning one feature off doesn't pull in the other's
    # protocol.
    add_library(tde_wayland_protocols OBJECT)
    target_link_libraries(tde_wayland_protocols PUBLIC Qt6::WaylandClient)

    set(TDE_WAYLAND_PROTOCOL_FILES "${WAYLAND_CORE_XML}")
    if(TDE_ENABLE_BLUR)
        list(APPEND TDE_WAYLAND_PROTOCOL_FILES
            "${CMAKE_CURRENT_SOURCE_DIR}/protocols/tech-blur-v1.xml")
        # Legacy KWin blur protocol (org_kde_kwin_blur, Plasma <= 6.6).
        # Built by default; disable at configure time with -DTDE_LEGACY_BLUR=OFF.
        # Enable the runtime fallback with: TDE_LEGACY_BLUR=1 ./tDE/tde-topbar
        if(TDE_LEGACY_BLUR)
            set(TDE_LEGACY_BLUR_BUILD ON)
            list(APPEND TDE_WAYLAND_PROTOCOL_FILES
                "${CMAKE_CURRENT_SOURCE_DIR}/protocols/kde-blur.xml")
            message(STATUS "tDE: legacy KDE blur protocol support ENABLED")
        endif()
    endif()
    if(TDE_ENABLE_BACKGROUND_SAMPLING)
        list(APPEND TDE_WAYLAND_PROTOCOL_FILES
            "${CMAKE_CURRENT_SOURCE_DIR}/protocols/ext-image-capture-source-v1.xml"
            "${CMAKE_CURRENT_SOURCE_DIR}/protocols/ext-image-copy-capture-v1.xml")
    endif()
    if(TDE_ENABLE_TOPLEVEL_TRACKING)
        list(APPEND TDE_WAYLAND_PROTOCOL_FILES
            "${CMAKE_CURRENT_SOURCE_DIR}/protocols/plasma-window-management.xml")
    endif()

    qt6_generate_wayland_protocol_client_sources(tde_wayland_protocols FILES
        ${TDE_WAYLAND_PROTOCOL_FILES}
    )
    # Generated headers land directly in the top-level build directory
    # regardless of which target triggered generation.
    target_include_directories(tde_wayland_protocols PUBLIC ${CMAKE_BINARY_DIR})

    if(TDE_ENABLE_BLUR)
        set(TDE_BLUR_LIBS Qt6::GuiPrivate Qt6::WaylandClient tde_wayland_protocols)
        if(TDE_LEGACY_BLUR_BUILD)
            target_compile_definitions(tde_wayland_protocols PUBLIC TDE_LEGACY_BLUR_ENABLED)
        endif()
    endif()
    if(TDE_ENABLE_BACKGROUND_SAMPLING)
        set(TDE_BACKGROUND_SAMPLING_LIBS Qt6::GuiPrivate Qt6::WaylandClient tde_wayland_protocols)
        target_compile_definitions(tde_wayland_protocols PUBLIC TDE_BACKGROUND_SAMPLING_ENABLED)
    endif()
    if(TDE_ENABLE_TOPLEVEL_TRACKING)
        set(TDE_TOPLEVEL_TRACKING_LIBS Qt6::WaylandClient tde_wayland_protocols)
        target_compile_definitions(tde_wayland_protocols PUBLIC TDE_TOPLEVEL_TRACKING_ENABLED)
    endif()
endif()

# -----------------------------------------------------------------------
# Shared backend code, used by more than one binary (AppModel by both
# dock and app menu; DesktopDaemon is its own binary but its header is
# also referenced by AppModel for the D-Bus interface name/path
# constants living alongside it). Built once as an object library and
# linked into whichever binaries need it, rather than recompiling per
# target or duplicating the source.
# -----------------------------------------------------------------------
add_library(tde_common OBJECT
    src/common/AppModel.cpp
    src/common/AppModel.h
)

# Header-only QObject (Q_OBJECT): AUTOMOC only runs on headers that are
# listed as target sources, otherwise its vtable/staticMetaObject never
# get generated. Only add the header when its protocol backend is enabled;
# otherwise moc would try to include generated Wayland headers that were
# deliberately not produced by the disabled protocol target.
if(TDE_ENABLE_TOPLEVEL_TRACKING)
    target_sources(tde_common PRIVATE src/common/ToplevelTracker.h)
    add_dependencies(tde_common tde_wayland_protocols)
endif()

target_include_directories(tde_common PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src/common
)

target_link_libraries(tde_common PUBLIC
    Qt6::Core
    Qt6::DBus
)

# TDE_TOPLEVEL_TRACKING_ENABLED is set here (on tde_common itself) rather
# than per-consumer, because tde_common is an OBJECT library -- it
# compiles AppModel.cpp exactly once with one fixed set of compile
# definitions shared by every executable that links it (tde-dock AND
# tde-daemon), not once per consumer. tde-daemon is a headless D-Bus
# service with no Wayland/QML involvement at all and never calls
# AppModel::setToplevelTracker() (only dock/main.cpp does), but
# AppModel.cpp's #include "ToplevelTracker.h" still pulls in
# QtWaylandClient and the generated protocol headers at COMPILE time
# for every consumer of tde_common regardless of whether anything
# constructs a ToplevelTracker -- so tde_common needs the real
# Qt6::WaylandClient dependency and generated-protocol include path
# here too, not just the bare compile definition, or tde-daemon's
# build of AppModel.cpp would fail to find those headers at all.
if(TDE_ENABLE_TOPLEVEL_TRACKING)
    target_compile_definitions(tde_common PUBLIC TDE_TOPLEVEL_TRACKING_ENABLED)
    target_link_libraries(tde_common PUBLIC ${TDE_TOPLEVEL_TRACKING_LIBS})
endif()

# -----------------------------------------------------------------------
# Topbar
# -----------------------------------------------------------------------
qt_add_executable(tde-topbar
    src/topbar/main.cpp
)

set(TOPBAR_QML_SOURCES
    src/common/DesktopPreferences.h
    src/common/Theme.h
    src/common/BatteryMonitor.h
    src/common/IconThemeProvider.h
    src/common/LayerShellHelper.h
    src/common/NetworkStatusModel.h
    src/common/BluetoothStatusModel.h
    src/common/MediaPlayerModel.h
    src/common/VolumeModel.h
    src/common/PowerManager.h
    src/common/DockRemote.h
    src/common/SettingsLauncher.h
)
if(TDE_ENABLE_BLUR)
    list(APPEND TOPBAR_QML_SOURCES src/common/PanelBlur.h)
endif()
if(TDE_ENABLE_BACKGROUND_SAMPLING)
    list(APPEND TOPBAR_QML_SOURCES src/common/BackgroundSampler.h)
endif()

qt_add_qml_module(tde-topbar
    URI TDEMoonlight.TopBar
    VERSION 1.0
    RESOURCE_PREFIX "/qt/qml"
    QML_FILES
        qml/topbar/TopBar.qml
        qml/topbar/StatusIcon.qml
        qml/topbar/NotifPill.qml
        qml/topbar/ControlPanel.qml
        qml/topbar/QuickSettingTile.qml
        qml/topbar/PowerMenu.qml
        qml/topbar/PowerMenuButton.qml
    SOURCES
        ${TOPBAR_QML_SOURCES}
)

target_link_libraries(tde-topbar PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::QuickEffects
    Qt6::DBus
    LayerShellQt::Interface
    ${TDE_BLUR_LIBS}
    ${TDE_BACKGROUND_SAMPLING_LIBS}
)

target_include_directories(tde-topbar PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/common
)

if(TDE_ENABLE_BLUR)
    target_compile_definitions(tde-topbar PRIVATE TDE_BLUR_ENABLED)
endif()
if(TDE_ENABLE_BACKGROUND_SAMPLING)
    target_compile_definitions(tde-topbar PRIVATE TDE_BACKGROUND_SAMPLING_ENABLED)
endif()

# -----------------------------------------------------------------------
# Dock
# -----------------------------------------------------------------------
qt_add_executable(tde-dock
    src/dock/main.cpp
)

set(DOCK_QML_SOURCES
    src/common/DesktopPreferences.h
    src/common/Theme.h
    src/common/IconThemeProvider.h
    src/common/MoonlightIcons.h
    src/common/LayerShellHelper.h
    src/dock/DockController.h
)
if(TDE_ENABLE_BLUR)
    list(APPEND DOCK_QML_SOURCES src/common/PanelBlur.h)
endif()

# ToplevelTracker.h deliberately NOT added to DOCK_QML_SOURCES here,
# unlike PanelBlur.h just above. PanelBlur.h is only ever #include'd
# from each executable's own main.cpp (never from anything compiled
# into tde_common), so it's MOC'd exactly once per executable that
# lists it. ToplevelTracker.h is different: AppModel.cpp (compiled
# into tde_common, see its own block below) already #include's it,
# which makes tde_common's own AUTOMOC pass generate and compile its
# moc output once. Also listing it here would make tde-dock's AUTOMOC
# generate a SECOND, separate moc_ToplevelTracker equivalent -- both
# ending up linked into the tde-dock binary (one directly, one via
# tde_common), which the linker then rejects as a duplicate definition
# of ToplevelTracker::staticMetaObject and friends. dock/main.cpp's own
# #include "ToplevelTracker.h" (to actually use the class) still works
# correctly without this -- it only needed to be removed as a
# SEPARATE AUTOMOC-tracked source, not as an #include.

qt_add_qml_module(tde-dock
    URI TDEMoonlight.Dock
    VERSION 1.0
    RESOURCE_PREFIX "/qt/qml"
    QML_FILES
        qml/dock/Dock.qml
        qml/dock/DockItem.qml
        qml/dock/AppMenu.qml
    SOURCES
        ${DOCK_QML_SOURCES}
)

target_link_libraries(tde-dock PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::DBus
    LayerShellQt::Interface
    tde_common
    ${TDE_BLUR_LIBS}
    ${TDE_TOPLEVEL_TRACKING_LIBS}
)

target_include_directories(tde-dock PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/common
)

if(TDE_ENABLE_BLUR)
    target_compile_definitions(tde-dock PRIVATE TDE_BLUR_ENABLED)
endif()
if(TDE_ENABLE_TOPLEVEL_TRACKING)
    target_compile_definitions(tde-dock PRIVATE TDE_TOPLEVEL_TRACKING_ENABLED)
endif()

# -----------------------------------------------------------------------
# Wallpaper
# -----------------------------------------------------------------------
qt_add_executable(tde-wallpaper
    src/wallpaper/main.cpp
)

qt_add_qml_module(tde-wallpaper
    URI TDEMoonlight.Wallpaper
    VERSION 1.0
    RESOURCE_PREFIX "/qt/qml"
    QML_FILES
        qml/wallpaper/WallpaperSurface.qml
    SOURCES
        src/common/WallpaperClient.h
        src/common/Theme.h
)
# Keep the built-in wallpapers inside the wallpaper executable as well as
# installing the shared files for tSettings. The background must still render
# when the session is launched before /usr/local/share is visible or when the
# installation prefix differs from /usr/local.
qt_add_resources(tde-wallpaper tde_wallpaper_assets
    PREFIX "/tde-wallpaper"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/assets/wallpapers"
    FILES
        assets/wallpapers/moonlight.jpg
        assets/wallpapers/dusk.jpg
        assets/wallpapers/aurora.jpg
)

target_link_libraries(tde-wallpaper PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::DBus
    LayerShellQt::Interface
)

target_include_directories(tde-wallpaper PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/common
)
# Development builds find the bundled images in the source tree.
target_compile_definitions(tde-wallpaper PRIVATE
    TDE_WALLPAPER_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets/wallpapers")

# Build metadata shared by tsettings and about-tde.
find_package(Git QUIET)
set(TDE_BUILD_INFO "unknown (not a git checkout)")
if(GIT_FOUND AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.git")
    execute_process(
        COMMAND ${GIT_EXECUTABLE} rev-parse --short HEAD
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
        OUTPUT_VARIABLE TDE_GIT_HASH
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
    )
    if(TDE_GIT_HASH)
        set(TDE_BUILD_INFO "${TDE_GIT_HASH}")
    endif()
endif()

# -----------------------------------------------------------------------
# techconfig GUI -- native Moonlight control center and updater frontend
# -----------------------------------------------------------------------
qt_add_executable(techconfig-gui src/techconfig-gui/main.cpp)
qt_add_qml_module(techconfig-gui
    URI TDE.Techconfig
    VERSION 1.0
    RESOURCE_PREFIX "/qt/qml"
    QML_FILES qml/techconfig/TechconfigWindow.qml
    RESOURCES assets/icons/tde-logo.png
)
if(TDE_ENABLE_BLUR)
    target_sources(techconfig-gui PRIVATE src/common/PanelBlur.h src/common/TAppWindow.h)
    target_link_libraries(techconfig-gui PRIVATE ${TDE_BLUR_LIBS})
    target_compile_definitions(techconfig-gui PRIVATE TDE_BLUR_ENABLED)
endif()
target_include_directories(techconfig-gui PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/common)
target_link_libraries(techconfig-gui PRIVATE Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2)
install(TARGETS techconfig-gui RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

# -----------------------------------------------------------------------
# tSettings (placeholder system settings app -- see
# src/common/SettingsLauncher.h and src/tsettings/main.cpp for what this
# currently is/isn't. Real enough to build and run, not yet a real
# settings app.)
# -----------------------------------------------------------------------
qt_add_executable(tsettings
    src/tsettings/main.cpp
)

file(GLOB TSETTINGS_ICONS RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS
     ${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/settings/*.png)
set(TSETTINGS_QML_SOURCES
    src/common/DesktopPreferences.h
    src/common/Theme.h
    src/common/WallpaperClient.h
    src/common/IconThemeProvider.h
    src/common/MoonlightIcons.h
    src/common/NetworkStatusModel.h
    src/common/BluetoothStatusModel.h
    src/common/VolumeModel.h
    src/common/PowerManager.h
    src/common/BatteryMonitor.h
    src/common/DisplaySettingsModel.h
    src/common/AccountsModel.h
    src/common/ScreenSharingModel.h
    src/tsettings/SystemInfo.h
)
if(TDE_ENABLE_BLUR)
    list(APPEND TSETTINGS_QML_SOURCES src/common/PanelBlur.h src/common/TAppWindow.h)
endif()

qt_add_qml_module(tsettings
    URI TDEMoonlight.Settings
    VERSION 1.0
    RESOURCE_PREFIX "/qt/qml"
    QML_FILES
        qml/settings/SettingsWindow.qml
        qml/settings/AboutPage.qml
        qml/decoration/TitleBar.qml
        qml/decoration/TitleBarControlButton.qml
    RESOURCES
        assets/icons/about-tde.png
        assets/icons/tde-logo.png
        ${TSETTINGS_ICONS}
    SOURCES
        ${TSETTINGS_QML_SOURCES}
)
if(TDE_ENABLE_BLUR)
    target_compile_definitions(tsettings PRIVATE TDE_BLUR_ENABLED)
endif()
target_compile_definitions(tsettings PRIVATE
    TDE_VERSION_STRING="${PROJECT_VERSION}"
    TDE_BUILD_INFO="${TDE_BUILD_INFO}")

target_compile_definitions(tsettings PRIVATE
    TDE_WALLPAPER_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets/wallpapers")

target_link_libraries(tsettings PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::DBus
    ${TDE_BLUR_LIBS}
)

target_include_directories(tsettings PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/common
)

# -----------------------------------------------------------------------
# About tDE -- real, buildable app matching
# tDE-Moonlight-Interface-AppBar.png. Version/build strings come from
# real metadata captured at configure time (git describe when the
# source is a git checkout, PROJECT_VERSION otherwise), not hardcoded
# placeholder text.
# -----------------------------------------------------------------------
qt_add_executable(about-tde
    src/about-tde/main.cpp
)

set(ABOUT_QML_SOURCES src/common/Theme.h)
if(TDE_ENABLE_BLUR)
    list(APPEND ABOUT_QML_SOURCES src/common/PanelBlur.h src/common/TAppWindow.h)
endif()

qt_add_qml_module(about-tde
    URI TDEMoonlight.About
    VERSION 1.0
    RESOURCE_PREFIX "/qt/qml"
    QML_FILES
        qml/about/AboutWindow.qml
        qml/decoration/TitleBar.qml
        qml/decoration/TitleBarControlButton.qml
    RESOURCES
        assets/icons/about-tde.png
    SOURCES
        ${ABOUT_QML_SOURCES}
)

target_compile_definitions(about-tde PRIVATE
    TDE_VERSION_STRING="${PROJECT_VERSION}"
    TDE_BUILD_INFO="${TDE_BUILD_INFO}"
)
if(TDE_ENABLE_BLUR)
    target_compile_definitions(about-tde PRIVATE TDE_BLUR_ENABLED)
endif()

target_link_libraries(about-tde PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::DBus
    ${TDE_BLUR_LIBS}
)

target_include_directories(about-tde PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/common
)

# -----------------------------------------------------------------------
# tClock
# -----------------------------------------------------------------------
qt_add_executable(tclock
    src/tclock/main.cpp
)
qt_add_qml_module(tclock
    URI TDEMoonlight.Clock
    VERSION 1.0
    RESOURCE_PREFIX "/qt/qml"
    QML_FILES
        qml/clock/ClockWindow.qml
        qml/decoration/TitleBar.qml
        qml/decoration/TitleBarControlButton.qml
    SOURCES
        src/common/Theme.h
        src/common/IconThemeProvider.h
        src/common/MoonlightIcons.h
        src/common/TAppWindow.h
)
if(TDE_ENABLE_BLUR)
    target_sources(tclock PRIVATE src/common/PanelBlur.h)
    target_link_libraries(tclock PRIVATE ${TDE_BLUR_LIBS})
    target_compile_definitions(tclock PRIVATE TDE_BLUR_ENABLED)
endif()
target_link_libraries(tclock PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::DBus
)
target_include_directories(tclock PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/common
)

# -----------------------------------------------------------------------
# tFiles and tTerminal
# -----------------------------------------------------------------------
pkg_check_modules(VTERM REQUIRED IMPORTED_TARGET vterm)

function(tde_add_app target uri qml)
    qt_add_executable(${target} src/${target}/main.cpp)
    qt_add_qml_module(${target}
        URI TDEMoonlight.${uri}
        VERSION 1.0
        RESOURCE_PREFIX "/qt/qml"
        QML_FILES
            ${qml}
            qml/decoration/TitleBar.qml
            qml/decoration/TitleBarControlButton.qml
        SOURCES
            src/common/Theme.h
            src/common/IconThemeProvider.h
            src/common/MoonlightIcons.h
            src/common/TAppWindow.h
            ${ARGN}
    )
    target_link_libraries(${target} PRIVATE Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::DBus)
    if(TDE_ENABLE_BLUR)
        target_sources(${target} PRIVATE src/common/PanelBlur.h)
        target_link_libraries(${target} PRIVATE ${TDE_BLUR_LIBS})
        target_compile_definitions(${target} PRIVATE TDE_BLUR_ENABLED)
    endif()
    target_include_directories(${target} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/common
        ${CMAKE_CURRENT_SOURCE_DIR}/src/${target})
endfunction()

tde_add_app(tfiles Files qml/files/FilesWindow.qml src/tfiles/FileModel.h)
tde_add_app(tterminal Terminal qml/terminal/TerminalWindow.qml
    src/tterminal/TerminalItem.h src/tterminal/TerminalItem.cpp)
target_link_libraries(tterminal PRIVATE PkgConfig::VTERM util)

# -----------------------------------------------------------------------
# Daemon (background D-Bus service, no GUI/QML)
# -----------------------------------------------------------------------
# Headless D-Bus service: only needs Core + DBus. It must NOT link tde_common
# -- that object library drags in AppModel/ToplevelTracker, whose Wayland
# protocol objects live in another OBJECT library that CMake does not link
# transitively into executables (-> undefined QtWayland::org_kde_plasma_*).
add_executable(tde-daemon
    src/daemon/main.cpp
    src/common/DesktopDaemon.cpp
    src/common/DesktopDaemon.h
)
set_target_properties(tde-daemon PROPERTIES AUTOMOC ON)
target_link_libraries(tde-daemon PRIVATE
    Qt6::Core
    Qt6::DBus
)
target_include_directories(tde-daemon PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/common
)

# -----------------------------------------------------------------------
# techconfig -- unified tDE command-line management utility
add_executable(techconfig src/techconfig/main.cpp)
target_link_libraries(techconfig PRIVATE Qt6::Core Qt6::DBus)
install(TARGETS techconfig RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

# -----------------------------------------------------------------------
# techDM -- independently buildable display-manager backend
add_subdirectory(src/techdm)

install(FILES packaging/pam/techdm.debian packaging/pam/techdm.fedora
        DESTINATION share/techDesktopEnvironment/pam)

# techCompositor -- tDE's own Wayland compositor
# -----------------------------------------------------------------------
# This is the session compositor, not a desktop client. It owns the display
# backend, input seat, output layout and scene graph, and implements xdg-shell
# plus wlr-layer-shell for tDE's wallpaper, dock and topbar.
# wlroots 0.19 includes the generated server-side layer-shell protocol
# header from its public header. Generate it here instead of depending on
# distro-specific pre-generated files.
find_program(WAYLAND_SCANNER wayland-scanner REQUIRED)
set(TDE_GENERATED_PROTOCOL_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated-protocols")
set(TDE_LAYER_SHELL_SERVER_HEADER
    "${TDE_GENERATED_PROTOCOL_DIR}/wlr-layer-shell-unstable-v1-protocol.h")
pkg_get_variable(WAYLAND_PROTOCOLS_DIR wayland-protocols pkgdatadir)
set(TDE_XDG_SHELL_XML "${WAYLAND_PROTOCOLS_DIR}/stable/xdg-shell/xdg-shell.xml")
set(TDE_XDG_SHELL_SERVER_HEADER
    "${TDE_GENERATED_PROTOCOL_DIR}/xdg-shell-protocol.h")
set(TDE_TECHBLUR_SERVER_HEADER
    "${TDE_GENERATED_PROTOCOL_DIR}/tech-blur-v1-protocol.h")
set(TDE_TECHBLUR_SERVER_CODE
    "${TDE_GENERATED_PROTOCOL_DIR}/tech-blur-v1-protocol.c")
add_custom_command(
    OUTPUT
        "${TDE_LAYER_SHELL_SERVER_HEADER}"
        "${TDE_XDG_SHELL_SERVER_HEADER}"
        "${TDE_TECHBLUR_SERVER_HEADER}"
        "${TDE_TECHBLUR_SERVER_CODE}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${TDE_GENERATED_PROTOCOL_DIR}"
    COMMAND ${WAYLAND_SCANNER} server-header
            "${CMAKE_CURRENT_SOURCE_DIR}/protocols/wlr-layer-shell-unstable-v1.xml"
            "${TDE_LAYER_SHELL_SERVER_HEADER}"
    COMMAND ${WAYLAND_SCANNER} server-header
            "${TDE_XDG_SHELL_XML}"
            "${TDE_XDG_SHELL_SERVER_HEADER}"
    COMMAND ${WAYLAND_SCANNER} server-header
            "${CMAKE_CURRENT_SOURCE_DIR}/protocols/tech-blur-v1.xml"
            "${TDE_TECHBLUR_SERVER_HEADER}"
    COMMAND ${WAYLAND_SCANNER} private-code
            "${CMAKE_CURRENT_SOURCE_DIR}/protocols/tech-blur-v1.xml"
            "${TDE_TECHBLUR_SERVER_CODE}"
    DEPENDS
        protocols/wlr-layer-shell-unstable-v1.xml
        protocols/tech-blur-v1.xml
        "${TDE_XDG_SHELL_XML}"
    VERBATIM
)
add_custom_target(tde_compositor_protocol_headers
    DEPENDS
        "${TDE_LAYER_SHELL_SERVER_HEADER}"
        "${TDE_XDG_SHELL_SERVER_HEADER}"
        "${TDE_TECHBLUR_SERVER_HEADER}"
        "${TDE_TECHBLUR_SERVER_CODE}")

add_executable(techCompositor
    src/compositor/main.c
    "${TDE_TECHBLUR_SERVER_CODE}"
)
add_dependencies(techCompositor tde_compositor_protocol_headers)
target_compile_definitions(techCompositor PRIVATE WLR_USE_UNSTABLE)
target_include_directories(techCompositor PRIVATE "${TDE_GENERATED_PROTOCOL_DIR}")
target_link_libraries(techCompositor PRIVATE
    PkgConfig::WLROOTS
    PkgConfig::WAYLAND_SERVER
    PkgConfig::XKBCOMMON
    PkgConfig::PIXMAN
)
install(TARGETS techCompositor RUNTIME DESTINATION bin)
install(FILES protocols/tech-blur-v1.xml
        DESTINATION share/techDesktopEnvironment/protocols)

install(PROGRAMS scripts/tde-session
        DESTINATION bin)
install(PROGRAMS scripts/techcompositor-session
        DESTINATION bin)
install(FILES packaging/techcompositor.desktop
        DESTINATION share/wayland-sessions)

install(FILES packaging/tclock.desktop packaging/tfiles.desktop
              packaging/tterminal.desktop packaging/tdisplay.desktop
        DESTINATION share/applications)
# Default-accent fallbacks for other launchers; tDE itself paints these live
# (src/common/MoonlightIcons.h).
install(FILES assets/icons/moonlight/tsettings.png assets/icons/moonlight/tclock.png
              assets/icons/moonlight/tfiles.png assets/icons/moonlight/tterminal.png
              assets/icons/moonlight/tdisplay.png
        DESTINATION share/icons/hicolor/256x256/apps)
install(FILES packaging/tsettings.desktop
        DESTINATION share/applications)
# Bundled wallpapers (same images as the web preview). tOS ships these too.
install(FILES assets/wallpapers/moonlight.jpg
              assets/wallpapers/dusk.jpg
              assets/wallpapers/aurora.jpg
        DESTINATION share/backgrounds/tde-moonlight)
# Each QML module is backed by an executable, so its QML, qmldir metadata and
# images are compiled into that binary under :/qt/qml/<URI>. QTP0001 plus the
# explicit RESOURCE_PREFIX above make this Qt's default resource import path.
# No build-tree QML_IMPORT_PATH or separately installed plugin directory is
# needed after "cmake --install".
install(TARGETS tde-topbar tde-dock tde-wallpaper tde-daemon tsettings about-tde tclock tfiles tterminal RUNTIME DESTINATION bin)
