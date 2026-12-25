qt6 = import('qt6')
qt6_dep = dependency('qt6', modules : ['Core', 'Gui', 'Widgets', 'Qml', 'Quick', 'QuickControls2', 'DBus'])
kf6_deps = [
    dependency('KF6ColorScheme', method : 'cmake', modules : ['KF6::ColorScheme']),
    dependency('KF6Config', method : 'cmake', modules : ['KF6::ConfigCore', 'KF6::ConfigGui']),
    dependency('KF6GuiAddons', method : 'cmake', modules : ['KF6::GuiAddons']),
    dependency('KF6IconThemes', method : 'cmake', modules : ['KF6::IconThemes']),
]

app_id = 'io.github.daaboulex.vkdaedalus'
color_schemes = get_option('breeze_color_schemes')
if color_schemes == ''
    color_schemes = get_option('prefix') / get_option('datadir') / 'color-schemes'
endif

configure_file(output : 'config_paths.hpp', configuration : conf_paths)

app_moc = qt6.compile_moc(
    headers : ['appearance.hpp', 'control_style.hpp', 'desktop_portal.hpp', 'games_model.hpp', 'overlay_settings.hpp', 'profiles_model.hpp'],
    dependencies : qt6_dep)
app_resources = qt6.compile_resources(sources : 'app.qrc')

app_window = static_library('app-window',
    'app_window.cpp', 'appearance.cpp', 'control_style.cpp', 'desktop_portal.cpp', 'desktop_sheet.cpp',
    'games_model.cpp', 'overlay_settings.cpp', 'profiles_model.cpp', app_moc,
    '../src/launchers/library.cpp', '../src/run_record.cpp', '../src/profile_share.cpp',
    '../src/config_serializer.cpp', '../src/settings_manager.cpp', '../src/logger.cpp',
    cpp_args : [
        '-DBREEZE_LIGHT_SCHEME="' + color_schemes / 'BreezeLight.colors' + '"',
        '-DBREEZE_DARK_SCHEME="' + color_schemes / 'BreezeDark.colors' + '"',
    ],
    dependencies : [qt6_dep, kf6_deps, launchers_dep])

executable('vkdaedalus',
    'main.cpp', app_resources,
    link_with : app_window,
    dependencies : [qt6_dep, kf6_deps, launchers_dep],
    install : true)

desktop_sheet_test = executable('desktop-sheet-test',
    'test/desktop_sheet_test.cpp', 'desktop_sheet.cpp')
test('desktop-sheet', desktop_sheet_test, args : files('sheets/gnome.conf', 'sheets/plasma.conf'))

app_models_test = executable('app-models-test',
    'test/models_test.cpp',
    link_with : app_window,
    dependencies : [qt6_dep, launchers_dep])
test('app-models', app_models_test, args : [meson.current_build_dir() / 'test-app-models'])

qt6_test_dep = dependency('qt6', modules : ['Test'])
desktop_portal_test = executable('desktop-portal-test',
    'test/desktop_portal_test.cpp',
    link_with : app_window,
    dependencies : [qt6_dep, qt6_test_dep])
test('desktop-portal', desktop_portal_test, args : [meson.current_build_dir() / 'test-desktop-portal'])

app_window_test = executable('app-window-test',
    'test/window_test.cpp', app_resources,
    qt6.compile_moc(sources : 'test/window_test.cpp', dependencies : [qt6_dep, qt6_test_dep]),
    link_with : app_window,
    dependencies : [qt6_dep, qt6_test_dep, kf6_deps, launchers_dep])
foreach desktop : ['KDE', 'GNOME', 'sway']
    test('app-window-' + desktop.to_lower(), app_window_test,
        args : [meson.current_build_dir() / 'test-app-window-' + desktop, desktop],
        timeout : 180)
endforeach

install_data('icons/vkdaedalus.svg',
    rename : app_id + '.svg',
    install_dir : get_option('datadir') / 'icons' / 'hicolor' / 'scalable' / 'apps')
install_data('icons/vkdaedalus-symbolic.svg',
    rename : app_id + '-symbolic.svg',
    install_dir : get_option('datadir') / 'icons' / 'hicolor' / 'symbolic' / 'apps')
install_data(app_id + '.desktop', install_dir : get_option('datadir') / 'applications')
