project('vkdaedalus', ['c', 'cpp'], version : '0.1.0', default_options: ['c_std=c2x', 'cpp_std=c++20', 'warning_level=3'])
if host_machine.cpu_family() == 'x86'
    add_global_arguments('-msse2', '-mfpmath=sse', language: ['c', 'cpp'])
endif
add_project_arguments('-Werror=return-type', language: ['c', 'cpp'])

layer_api_major = 1
layer_api_minor = 3
layer_api_patch = 223
layer_api_version = '@0@.@1@.@2@'.format(layer_api_major, layer_api_minor, layer_api_patch)

cpp = meson.get_compiler('cpp')

library_arch = cpp.sizeof('void*') == 8 ? '64' : '32'

vkBasalt_include_path = ''

lib_dir = get_option('libdir')
ld_lib_dir_vkdaedalus = ''

if get_option('append_libdir_vkdaedalus')
    lib_dir = join_paths(lib_dir, 'vkdaedalus')
    ld_lib_dir_vkdaedalus = get_option('prefix') + '/$LIB/vkdaedalus/'
endif

conf_paths = configuration_data()
conf_paths.set_quoted('SYSCONFDIR', join_paths(get_option('prefix'), get_option('sysconfdir')))
conf_paths.set_quoted('DATADIR', join_paths(get_option('prefix'), get_option('datadir')))
reshade_include_dir = join_paths(get_option('datadir'), 'vkdaedalus', 'reshade-include')
conf_paths.set_quoted('RESHADE_INCLUDE_DIR', join_paths(get_option('prefix'), reshade_include_dir))
conf_paths.set('VKBASALT_LAYER_API_MAJOR', layer_api_major)
conf_paths.set('VKBASALT_LAYER_API_MINOR', layer_api_minor)
conf_paths.set('VKBASALT_LAYER_API_PATCH', layer_api_patch)

if get_option('with_so') or get_option('with_app')
    launchers_deps = [dependency('sqlite3'), dependency('yaml-0.1'), dependency('nlohmann_json')]
    launchers_lib = static_library('launchers',
        'src/launchers/games.cpp', 'src/launchers/steam.cpp', 'src/launchers/vdf.cpp',
        'src/launchers/lutris.cpp', 'src/launchers/yaml_text.cpp',
        'src/launchers/heroic.cpp', 'src/launchers/faugus.cpp', 'src/launchers/processes.cpp',
        'src/file_text.cpp',
        dependencies : launchers_deps)
    launchers_dep = declare_dependency(link_with : launchers_lib, dependencies : launchers_deps,
        include_directories : include_directories('src'))
endif

if get_option('with_so')
    stb_dep = subproject('stb').get_variable('stb_dep').as_system()
    stb_image_resize_dep = subproject('stb_image_resize').get_variable('stb_image_resize_dep').as_system()
    imgui_dep = subproject('imgui').get_variable('imgui_dep').as_system()
    reshade_dep = subproject('reshade').get_variable('reshade_dep').as_system()
    anticheat_rules_ini = subproject('filedetectionrulesets').get_variable('anticheat_rules_ini')
    tomlplusplus_dep = subproject('tomlplusplus').get_variable('tomlplusplus_dep').as_system()
    reshade_fxh = subproject('reshade-shaders').get_variable('reshade_fxh')

    subdir('src')

    test('shaders-compile-and-cache-round-trip', test_shaders_exe,
        args : [
            '--cache-verify',
            meson.project_source_root() / 'test' / 'language',
            meson.project_source_root() / 'test' / 'lut',
            meson.project_source_root() / 'test' / 'effects',
            meson.project_source_root() / 'test' / 'live_uniforms',
            meson.project_source_root() / 'test' / 'textures',
        ],
        env : {'XDG_CACHE_HOME' : meson.current_build_dir() / 'test-xdg-cache'},
        timeout : 300)

    test('live-uniform-lowering', test_shaders_exe,
        args : [
            '--require-live-uniforms',
            '--cache-verify',
            meson.project_source_root() / 'test' / 'live_uniforms',
        ],
        env : {'XDG_CACHE_HOME' : meson.current_build_dir() / 'test-live-uniform-cache'},
        timeout : 60)

    input_map_test = executable('reshade-input-map-test',
        'test/reshade_input_map_test.cpp',
        include_directories : include_directories('src'),
        dependencies : [reshade_dep])
    test('reshade-input-map', input_map_test)

    reshade_pass_utils_test = executable('reshade-pass-utils-test',
        'test/reshade_pass_utils_test.cpp',
        include_directories : include_directories('src'),
        dependencies : [reshade_dep])
    test('reshade-pass-utils', reshade_pass_utils_test)

    device_limits_test = executable('device-limits-test',
        'test/device_limits_test.cpp',
        include_directories : include_directories('src'))
    test('device-limits', device_limits_test)

    format_features_test = executable('format-features-test',
        'test/format_features_test.cpp',
        include_directories : include_directories('src'))
    test('format-features', format_features_test)

    gpu_assignment_test = executable('gpu-assignment-test',
        'test/gpu_assignment_test.cpp',
        include_directories : include_directories('src'))
    test('gpu-assignment', gpu_assignment_test)

    offload_hand_off_test = executable('offload-hand-off-test',
        'test/offload_hand_off_test.cpp', 'src/hand_off.cpp', 'src/logger.cpp',
        include_directories : include_directories('src'))
    test('offload-hand-off', offload_hand_off_test)

    gpu_chain_failure_test = executable('gpu-chain-failure-test',
        'test/gpu_chain_failure_test.cpp', 'src/gpu_chain.cpp', 'src/fake_swapchain.cpp', 'src/command_buffer.cpp', 'src/memory.cpp',
        'src/format.cpp', 'src/logger.cpp', 'src/effects/effect_shared_copy.cpp', 'src/effects/effect_transfer.cpp',
        include_directories : include_directories('src'))
    test('gpu-chain-failure', gpu_chain_failure_test)

    frame_generation_test = executable('frame-generation-test',
        'test/frame_generation_test.cpp', 'src/frame_generation.cpp', 'src/toml_edit.cpp', 'src/file_text.cpp',
        include_directories : include_directories('src'),
        dependencies : [tomlplusplus_dep, dl_dep])
    test('frame-generation', frame_generation_test,
        args : [meson.current_build_dir() / 'test-frame-generation'])

    mako_config_test = executable('mako-config-test',
        'test/mako_config_test.cpp', 'src/mako_config.cpp', 'src/frame_generation.cpp', 'src/toml_edit.cpp', 'src/file_text.cpp',
        include_directories : include_directories('src'),
        dependencies : [tomlplusplus_dep, dl_dep])
    test('mako-config', mako_config_test,
        args : [meson.current_build_dir() / 'test-mako-config'])

    profile_undo_test = executable('profile-undo-test',
        'test/profile_undo_test.cpp', 'src/profile_undo.cpp',
        include_directories : include_directories('src'))
    test('profile-undo', profile_undo_test)

    mako_status_test = executable('mako-status-test',
        'test/mako_status_test.cpp', 'src/mako_status.cpp',
        include_directories : include_directories('src'))
    test('mako-status', mako_status_test,
        args : [meson.current_build_dir() / 'test-mako-status'])

    reshade_uniform_write_test = executable('reshade-uniform-write-test',
        'test/reshade_uniform_write_test.cpp', 'src/logger.cpp',
        include_directories : include_directories('src'),
        dependencies : [reshade_dep])
    test('reshade-uniform-write', reshade_uniform_write_test)

    shader_cache_bounds_test = executable('shader-cache-bounds-test',
        'test/shader_cache_bounds_test.cpp', 'src/shader_cache.cpp', 'src/logger.cpp',
        include_directories : include_directories('src'),
        dependencies : [reshade_dep, dl_dep])
    test('shader-cache-bounds', shader_cache_bounds_test)

    include_lookup_test = executable('include-lookup-test',
        'test/include_lookup_test.cpp', 'src/shader_cache.cpp', 'src/logger.cpp',
        include_directories : include_directories('src'),
        dependencies : [reshade_dep, dl_dep])
    test('include-lookup-lists-a-folder-once', include_lookup_test,
        args : [meson.current_build_dir() / 'test-include-lookup'],
        env : {'XDG_CACHE_HOME' : meson.current_build_dir() / 'test-include-lookup-cache'})

    shader_cache_disk_test = executable('shader-cache-disk-test',
        'test/shader_cache_disk_test.cpp', 'src/shader_cache.cpp', 'src/logger.cpp',
        include_directories : include_directories('src'),
        dependencies : [reshade_dep, dl_dep])
    test('shader-cache-disk', shader_cache_disk_test,
        args : [meson.project_source_root() / 'test' / 'effects' / 'solid_fill.fx'],
        env : {'XDG_CACHE_HOME' : meson.current_build_dir() / 'test-disk-cache'})

    layer_compile_env_test = executable('layer-compile-env-test',
        'test/layer_compile_env_test.cpp', 'src/shader_cache.cpp', 'src/logger.cpp',
        include_directories : include_directories('src'),
        dependencies : [reshade_dep, dl_dep])
    test('layer-compile-environment', layer_compile_env_test,
        args : [
            meson.project_source_root() / 'test' / 'language' / 'reshade_version.fx',
            meson.project_source_root() / 'test' / 'language' / 'gather_compat.fx',
        ],
        env : {'XDG_CACHE_HOME' : meson.current_build_dir() / 'test-layer-env-cache'})

    preprocessor_defs_test = executable('preprocessor-defs-test',
        'test/preprocessor_defs_test.cpp', 'src/reshade_parser.cpp', 'src/shader_cache.cpp', 'src/config.cpp',
        'src/config_serializer.cpp', 'src/logger.cpp',
        include_directories : include_directories('src'),
        dependencies : [reshade_dep, dl_dep])
    test('preprocessor-defs', preprocessor_defs_test,
        args : [meson.project_source_root() / 'test' / 'language' / 'layer_set_define.fx'],
        env : {
            'XDG_CACHE_HOME' : meson.current_build_dir() / 'test-preprocessor-defs-cache',
            'XDG_CONFIG_HOME' : meson.current_build_dir() / 'test-preprocessor-defs-config',
        })

    spirv_binding_test = executable('spirv-binding-test',
        'test/spirv_binding_test.cpp', 'src/shader_cache.cpp', 'src/logger.cpp',
        include_directories : include_directories('src'),
        dependencies : [reshade_dep, dl_dep])
    test('spirv-binding', spirv_binding_test,
        args : [meson.project_source_root() / 'test' / 'language' / 'binding_order.fx', '15'],
        env : {'XDG_CACHE_HOME' : meson.current_build_dir() / 'test-spirv-binding-cache'})

    compile_error_test = executable('compile-error-test',
        'test/compile_error_test.cpp', 'src/shader_cache.cpp', 'src/logger.cpp',
        include_directories : include_directories('src'),
        dependencies : [reshade_dep, dl_dep])
    test('compile-error', compile_error_test,
        args : [meson.project_source_root() / 'test' / 'broken' / 'store_typo.fx'],
        env : {'XDG_CACHE_HOME' : meson.current_build_dir() / 'test-compile-error-cache'})

    uses_depth_test = executable('uses-depth-test',
        'test/uses_depth_test.cpp', 'src/shader_cache.cpp', 'src/logger.cpp',
        include_directories : include_directories('src'),
        dependencies : [reshade_dep, dl_dep])
    test('uses-depth', uses_depth_test,
        args : [
            meson.project_source_root() / 'test' / 'effects' / 'depth_semantic_smoke.fx', 'depth',
            meson.project_source_root() / 'test' / 'language' / 'second_depth.fx', 'depth',
            meson.project_source_root() / 'test' / 'language' / 'depth_through_parameter.fx', 'depth',
            meson.project_source_root() / 'test' / 'effects' / 'uniform_smoke.fx', 'none',
            meson.project_source_root() / 'test' / 'language' / 'uncalled_depth_helper.fx', 'none',
            meson.project_source_root() / 'test' / 'language' / 'depth_in_one_technique.fx', 'none,depth',
        ],
        env : {'XDG_CACHE_HOME' : meson.current_build_dir() / 'test-uses-depth-cache'})

    lut_cube_test = executable('lut-cube-test',
        'test/lut_cube_test.cpp', 'src/lut_cube.cpp',
        include_directories : include_directories('src'))
    test('lut-cube', lut_cube_test, args : [meson.current_build_dir() / 'test-lut-cube'])

    dds_bounds_test = executable('dds-bounds-test',
        'test/dds_bounds_test.cpp', 'src/stb_image.c',
        include_directories : include_directories('src'),
        dependencies : [stb_dep])
    test('dds-bounds', dds_bounds_test,
        args : [meson.project_source_root() / 'test' / 'textures' / 'solid.dds'])

    swapchain_create_info_test = executable('swapchain-create-info-test',
        'test/swapchain_create_info_test.cpp', 'src/logger.cpp',
        include_directories : include_directories('src'))
    test('swapchain-create-info', swapchain_create_info_test)

    layer_queue_test = executable('layer-queue-test',
        'test/layer_queue_test.cpp',
        include_directories : include_directories('src'))
    test('layer-queue', layer_queue_test)

    config_own_write_test = executable('config-own-write-test',
        'test/config_own_write_test.cpp', 'src/config.cpp', 'src/config_serializer.cpp', 'src/logger.cpp',
        include_directories : include_directories('src'))
    test('config-own-write', config_own_write_test,
        args : [meson.current_build_dir() / 'test-config-own-write'],
        timeout : 60)

    config_values_test = executable('config-values-test',
        'test/config_values_test.cpp', 'src/config.cpp', 'src/config_serializer.cpp', 'src/logger.cpp',
        include_directories : include_directories('src'))
    test('config-values', config_values_test,
        args : [meson.current_build_dir() / 'test-config-values'])

    input_backend_test = executable('input-backend-test',
        'test/input_backend_test.cpp', 'src/wayland_display.cpp', 'src/logger.cpp',
        include_directories : include_directories('src'))
    test('input-backend', input_backend_test)

    ui_map_test = executable('ui-map-test',
        'test/ui_map_test.cpp', 'src/overlay/ui_map.cpp', 'src/logger.cpp',
        include_directories : include_directories('src'),
        dependencies : [imgui_dep])
    test('ui-map', ui_map_test, args : [meson.current_build_dir() / 'ui-map-test.map'])

    overlay_style_test = executable('overlay-style-test',
        'test/overlay_style_test.cpp', 'src/overlay/overlay_style.cpp', 'src/overlay/palette.cpp', 'src/overlay/desktop_colours.cpp', 'src/overlay/widgets.cpp', 'src/overlay/frame_draw.cpp', 'src/overlay/ui_map.cpp', 'src/logger.cpp', overlay_fonts,
        include_directories : include_directories('src'),
        dependencies : [imgui_dep])
    test('overlay-style', overlay_style_test)

    gpu_probe_names_test = executable('gpu-probe-names-test',
        'test/gpu_probe_names_test.cpp',
        include_directories : include_directories('src'))
    test('gpu-probe-names', gpu_probe_names_test)

    drm_usage_test = executable('drm-usage-test',
        'test/drm_usage_test.cpp',
        include_directories : include_directories('src'))
    test('drm-usage', drm_usage_test)

    nvml_stand_in = shared_library('nvidia-ml', 'test/nvml-stand-in/nvml_stand_in.c', soversion : '1')
    gpu_readings_test = executable('gpu-readings-test',
        'test/gpu_readings_test.cpp', 'src/gpu_probe.cpp', 'src/instance_gpus.cpp', 'src/logger.cpp',
        include_directories : include_directories('src'),
        dependencies : [dl_dep])
    test('gpu-readings', gpu_readings_test,
        args : [meson.current_build_dir() / 'test-gpu-readings'],
        depends : nvml_stand_in,
        env : {'LD_LIBRARY_PATH' : meson.current_build_dir()})

    effect_compile_jobs_test = executable('effect-compile-jobs-test',
        'test/effect_compile_jobs_test.cpp', 'src/logger.cpp',
        include_directories : include_directories('src'),
        dependencies : [dependency('threads'), process_end_dep])
    test('effect-compile-jobs', effect_compile_jobs_test, timeout : 60)

    folder_listing_test = executable('folder-listing-test',
        'test/folder_listing_test.cpp', 'src/overlay/folder_listing.cpp',
        include_directories : include_directories('src'))
    test('folder-listing', folder_listing_test, args : [meson.current_build_dir() / 'test-folder-listing'])

    pack_search_test = executable('pack-search-test',
        'test/pack_search_test.cpp', 'src/overlay/pack_search.cpp', 'src/config_serializer.cpp', 'src/logger.cpp',
        include_directories : include_directories('src'),
        dependencies : [dependency('threads'), process_end_dep])
    test('pack-search', pack_search_test, args : [meson.current_build_dir() / 'test-pack-search'], timeout : 60)

    background_work_test = executable('background-work-test',
        'test/background_work_test.cpp', 'src/logger.cpp',
        include_directories : include_directories('src'),
        dependencies : [dependency('threads'), process_end_dep])
    test('background-work', background_work_test, timeout : 30)

    settings_depth_test = executable('settings-depth-test',
        'test/settings_depth_test.cpp', 'src/settings_manager.cpp', 'src/config_serializer.cpp', 'src/logger.cpp',
        include_directories : include_directories('src'))
    test('settings-depth', settings_depth_test,
        args : [meson.current_build_dir() / 'test-settings-depth-config'])

    compile_defines_test = executable('compile-defines-test',
        'test/compile_defines_test.cpp',
        include_directories : include_directories('src'),
        dependencies : [reshade_dep])
    test('compile-defines', compile_defines_test)

    reshade_effect_files_test = executable('reshade-effect-files-test',
        'test/reshade_effect_files_test.cpp',
        include_directories : include_directories('src'))
    test('reshade-effect-files', reshade_effect_files_test)

    reshade_texture_utils_test = executable('reshade-texture-utils-test',
        'test/reshade_texture_utils_test.cpp', 'src/stb_image_resize2.c',
        include_directories : include_directories('src'),
        dependencies : [stb_image_resize_dep, reshade_dep])
    test('reshade-texture-utils', reshade_texture_utils_test)

    effect_timing_test = executable('effect-timing-test',
        'test/effect_timing_test.cpp',
        include_directories : include_directories('src'))
    test('effect-timing', effect_timing_test)

    latency_stats_test = executable('latency-stats-test',
        'test/latency_stats_test.cpp',
        include_directories : include_directories('src'))
    test('latency-stats', latency_stats_test, args : [files('LATENCY.md')])

    reshade_uniform_storage_test = executable('reshade-uniform-storage-test',
        'test/reshade_uniform_storage_test.cpp',
        include_directories : include_directories('src'),
        dependencies : [reshade_dep])
    test('reshade-uniform-storage', reshade_uniform_storage_test)

    live_uniform_policy_test = executable('live-uniform-policy-test',
        'test/live_uniform_policy_test.cpp',
        include_directories : include_directories('src'),
        dependencies : [reshade_dep])
    test('live-uniform-policy', live_uniform_policy_test)

    effect_selection_test = executable('effect-selection-test',
        'test/effect_selection_test.cpp',
        include_directories : include_directories('src'))
    test('effect-selection', effect_selection_test)

    anticheat_files_test = executable('anticheat-files-test',
        'test/anticheat_files_test.cpp', 'src/anticheat_files.cpp', 'src/config_serializer.cpp', 'src/logger.cpp',
        include_directories : include_directories('src'),
        dependencies : [dependency('threads'), process_end_dep])
    test('anticheat-files', anticheat_files_test, args : [meson.current_build_dir() / 'test-anticheat-files'])

    conflicting_layer_stand_in = shared_library('vkbasalt', 'test/conflicting-layer/stand_in.c', install : false)
    conflicting_layer_test = executable('conflicting-layer-test',
        'test/conflicting_layer_test.cpp', 'src/util.cpp',
        include_directories : include_directories('src'),
        dependencies : [dl_dep])
    test('conflicting-layer', conflicting_layer_test, args : [conflicting_layer_stand_in.full_path()], depends : conflicting_layer_stand_in)

    layer_loads_test = executable('layer-loads-test',
        'test/layer_loads_test.cpp',
        export_dynamic : true,
        dependencies : [dl_dep])
    test('layer-loads', layer_loads_test, args : [layer_lib.full_path(), input_hook_lib.full_path(), meson.current_build_dir() / 'test-layer-loads'],
        depends : [layer_lib, input_hook_lib])

    logger_cost_test = executable('logger-cost-test',
        'test/logger_cost_test.cpp', 'src/logger.cpp',
        include_directories : include_directories('src'))
    test('logger-cost', logger_cost_test)

    state_log_test = executable('state-log-test',
        'test/state_log_test.cpp', 'src/logger.cpp',
        include_directories : include_directories('src'))
    test('state-log', state_log_test, args : [meson.current_build_dir() / 'test-state-log'])

    report_test = executable('report-test',
        'test/report_test.cpp',
        include_directories : include_directories('src'))
    test('report', report_test)

    x11_input_filter_test = executable('x11-input-filter-test',
        'test/x11_input_filter_test.cpp',
        include_directories : include_directories('src'),
        dependencies : [x11_dep.partial_dependency(compile_args : true, includes : true)])
    test('x11-input-filter', x11_input_filter_test)

    prefix_holder_test = executable('prefix-holder-test',
        'test/prefix_holder_test.cpp',
        include_directories : include_directories('src'))
    test('prefix-holder', prefix_holder_test)

    hud_test = executable('hud-test',
        'test/hud_test.cpp',
        include_directories : include_directories('src'))
    test('hud', hud_test)

    overlay_colour_test = executable('overlay-colour-test',
        'test/overlay_colour_test.cpp',
        include_directories : include_directories('src'))
    test('overlay-colour', overlay_colour_test)

    launch_notice_test = executable('launch-notice-test',
        'test/launch_notice_test.cpp',
        include_directories : include_directories('src'))
    test('launch-notice', launch_notice_test)

    program_scope_test = executable('program-scope-test',
        'test/program_scope_test.cpp', 'src/program_scope.cpp', 'src/anticheat_files.cpp', 'src/config_serializer.cpp', 'src/logger.cpp',
        include_directories : include_directories('src'),
        dependencies : [dependency('threads'), process_end_dep])
    test('program-scope', program_scope_test, args : [meson.current_build_dir() / 'test-program-scope-config'])

    launch_options_test = executable('launch-options-test',
        'test/launch_options_test.cpp',
        include_directories : include_directories('src'))
    test('launch-options', launch_options_test)

    steam_games_test = executable('steam-games-test',
        'test/steam_games_test.cpp',
        dependencies : launchers_dep)
    test('steam-games', steam_games_test,
        args : [meson.current_build_dir() / 'test-steam-games'])

    launcher_games_test = executable('launcher-games-test',
        'test/launcher_games_test.cpp',
        dependencies : launchers_dep)
    test('launcher-games', launcher_games_test,
        args : [meson.current_build_dir() / 'test-launcher-games'])

    yaml_text_test = executable('yaml-text-test',
        'test/yaml_text_test.cpp',
        dependencies : launchers_dep)
    test('yaml-text', yaml_text_test)

    started_command_test = executable('started-command-test',
        'test/started_command_test.cpp', 'src/started_command.cpp',
        include_directories : include_directories('src'))
    test('started-command', started_command_test,
        args : [meson.current_build_dir() / 'test-started-command'])

    run_record_test = executable('run-record-test',
        'test/run_record_test.cpp', 'src/run_record.cpp', 'src/file_text.cpp',
        include_directories : include_directories('src'))
    test('run-record', run_record_test,
        args : [meson.current_build_dir() / 'test-run-record'])

    library_test = executable('library-test',
        'test/library_test.cpp', 'src/launchers/library.cpp',
        include_directories : include_directories('src'))
    test('library', library_test)

    profile_share_test = executable('profile-share-test',
        'test/profile_share_test.cpp', 'src/profile_share.cpp',
        include_directories : include_directories('src'))
    test('profile-share', profile_share_test)

    settings_manager_test = executable('settings-manager-test',
        'test/settings_manager_test.cpp', 'src/settings_manager.cpp', 'src/config_serializer.cpp', 'src/logger.cpp',
        include_directories : include_directories('src'),
        dependencies : [dependency('threads')])
    test('settings-manager', settings_manager_test,
        args : [meson.current_build_dir() / 'test-settings-manager'])

    active_profile_test = executable('active-profile-test',
        'test/active_profile_test.cpp', 'src/program_scope.cpp', 'src/anticheat_files.cpp', 'src/config_serializer.cpp', 'src/logger.cpp',
        include_directories : include_directories('src'),
        dependencies : [dependency('threads'), process_end_dep])
    test('active-profile', active_profile_test,
        args : [meson.current_build_dir() / 'test-active-profile-config'])

    shared_profiles_test = executable('shared-profiles-test',
        'test/shared_profiles_test.cpp', 'src/config_serializer.cpp', 'src/logger.cpp',
        include_directories : include_directories('src'))
    test('shared-profiles', shared_profiles_test,
        args : [meson.current_build_dir() / 'test-shared-profiles'])

    config_folder_move_test = executable('config-folder-move-test',
        'test/config_folder_move_test.cpp', 'src/config_serializer.cpp', 'src/logger.cpp',
        include_directories : include_directories('src'))
    test('config-folder-move', config_folder_move_test,
        args : [meson.current_build_dir() / 'test-config-folder-move'])

    mouse_frame_test = executable('mouse-frame-snapshot-test',
        'test/mouse_frame_snapshot_test.cpp', 'src/mouse_input.cpp',
        include_directories : include_directories('src'),
        dependencies : [x11_dep, xi_dep])
    test('mouse-frame-snapshot', mouse_frame_test)

    wayland_pointer_state_test = executable('wayland-pointer-state-test',
        'test/wayland_pointer_state_test.cpp',
        include_directories : include_directories('src'))
    test('wayland-pointer-state', wayland_pointer_state_test)

    wayland_refresh_test = executable('wayland-refresh-test',
        'test/wayland_refresh_test.cpp', 'src/wayland_refresh.cpp', 'src/logger.cpp',
        presentation_client_h, presentation_server_h, presentation_code,
        include_directories : include_directories('src'),
        dependencies : [wayland_client_dep, dependency('wayland-server')])
    test('wayland-refresh', wayland_refresh_test)

    frame_layout_test = executable('frame-layout-test',
        'test/frame_layout_test.cpp',
        include_directories : include_directories('src'))
    test('frame-layout', frame_layout_test)

    desktop_scale_test = executable('desktop-scale-test',
        'test/desktop_scale_test.cpp',
        include_directories : include_directories('src'))
    test('desktop-scale', desktop_scale_test)

    motion_test = executable('motion-test',
        'test/motion_test.cpp',
        include_directories : include_directories('src'))
    test('motion', motion_test)

    chain_rows_test = executable('chain-rows-test',
        'test/chain_rows_test.cpp',
        include_directories : include_directories('src'))
    test('chain-rows', chain_rows_test)

    elide_start_test = executable('elide-start-test',
        'test/elide_start_test.cpp',
        include_directories : include_directories('src'))
    test('elide-start', elide_start_test)

    definition_title_test = executable('definition-title-test',
        'test/definition_title_test.cpp',
        include_directories : include_directories('src'))
    test('definition-title', definition_title_test)

    log_search_test = executable('log-search-test',
        'test/log_search_test.cpp',
        include_directories : include_directories('src'))
    test('log-search', log_search_test)

    frame_generation_place_test = executable('frame-generation-place-test',
        'test/frame_generation_place_test.cpp',
        include_directories : include_directories('src'))
    test('frame-generation-place', frame_generation_place_test)

    shader_test_result_test = executable('shader-test-result-test',
        'test/shader_test_result_test.cpp',
        include_directories : include_directories('src'))
    test('shader-test-result', shader_test_result_test)

    status_badge_test = executable('status-badge-test',
        'test/status_badge_test.cpp', 'src/mako_status.cpp',
        include_directories : include_directories('src'))
    test('status-badge', status_badge_test)

    input_blocker_test = executable('input-blocker-test',
        'test/input_blocker_test.cpp', 'src/input_blocker.cpp', 'src/logger.cpp',
        include_directories : include_directories('src'),
        dependencies : [x11_dep])
    test('input-blocker', input_blocker_test)

    input_hook_driver = shared_module('input-hook-driver', 'test/input-hook/driver.c', input_protocol_headers,
        include_directories : include_directories('src'),
        dependencies : [wayland_client_dep])
    input_hook_test = executable('input-hook-test', 'test/input_hook_test.cpp', input_protocol_headers, input_protocol_code,
        include_directories : include_directories('src', 'test'),
        dependencies : [wayland_client_dep, dl_dep])
    input_hook_env = environment()
    input_hook_env.set('LD_PRELOAD', input_hook_lib.full_path())
    input_hook_env.append('ASAN_OPTIONS', 'verify_asan_link_order=0', separator : ':')
    test('input-hook', input_hook_test,
        args : [input_hook_driver.full_path()],
        env : input_hook_env,
        depends : [input_hook_driver, input_hook_lib])

    summary({
        'wayland-client' : wayland_client_dep.version(),
        'pointer warp event handled' : cpp.has_header_symbol('wayland-client-protocol.h', 'WL_POINTER_WARP_SINCE_VERSION', dependencies : wayland_client_dep),
        'high-resolution scroll handled' : cpp.has_header_symbol('wayland-client-protocol.h', 'WL_POINTER_AXIS_VALUE120_SINCE_VERSION', dependencies : wayland_client_dep),
    }, section : 'Wayland', bool_yn : true)
endif

if get_option('with_json')
    subdir('config')
endif

if get_option('with_app')
    subdir('app')
endif
