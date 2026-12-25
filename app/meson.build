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
    headers : ['appearance.hpp', 'games_model.hpp', 'profiles_model.hpp'],
    dependencies : qt6_dep)
app_resources = qt6.compile_resources(sources : 'app.qrc')

executable('vkdaedalus',
    'main.cpp', 'appearance.cpp', 'games_model.cpp', 'profiles_model.cpp', app_moc, app_resources,
    '../src/launchers/games.cpp', '../src/launchers/library.cpp', '../src/launchers/steam.cpp', '../src/launchers/vdf.cpp',
    '../src/run_record.cpp', '../src/profile_share.cpp', '../src/file_text.cpp',
    '../src/config_serializer.cpp', '../src/logger.cpp',
    include_directories : include_directories('../src'),
    cpp_args : [
        '-DBREEZE_LIGHT_SCHEME="' + color_schemes / 'BreezeLight.colors' + '"',
        '-DBREEZE_DARK_SCHEME="' + color_schemes / 'BreezeDark.colors' + '"',
    ],
    dependencies : [qt6_dep, kf6_deps],
    install : true)

app_models_moc = qt6.compile_moc(
    headers : ['games_model.hpp', 'profiles_model.hpp'],
    dependencies : qt6_dep)
app_models_test = executable('app-models-test',
    'test/models_test.cpp', 'games_model.cpp', 'profiles_model.cpp', app_models_moc,
    '../src/launchers/games.cpp', '../src/launchers/library.cpp', '../src/launchers/steam.cpp', '../src/launchers/vdf.cpp',
    '../src/run_record.cpp', '../src/profile_share.cpp', '../src/file_text.cpp',
    '../src/config_serializer.cpp', '../src/logger.cpp',
    include_directories : include_directories('../src'),
    dependencies : dependency('qt6', modules : ['Core']))
test('app-models', app_models_test, args : [meson.current_build_dir() / 'test-app-models'])

install_data('icons/vkdaedalus.svg',
    rename : app_id + '.svg',
    install_dir : get_option('datadir') / 'icons' / 'hicolor' / 'scalable' / 'apps')
install_data('icons/vkdaedalus-symbolic.svg',
    rename : app_id + '-symbolic.svg',
    install_dir : get_option('datadir') / 'icons' / 'hicolor' / 'symbolic' / 'apps')
install_data(app_id + '.desktop', install_dir : get_option('datadir') / 'applications')
