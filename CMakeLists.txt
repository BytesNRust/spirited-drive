cmake_minimum_required(VERSION 3.24)
project(tnfs VERSION 0.22.2 LANGUAGES C)

# The version players see (cmake/tnfs_version.cmake: a release build on a tag, else a "-dev" one).
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/tnfs_version.cmake)
find_package(Git QUIET)
if(GIT_FOUND)
    execute_process(COMMAND ${GIT_EXECUTABLE} describe --tags --exact-match --match "v[0-9]*"
                    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} OUTPUT_VARIABLE TNFS_GIT_TAG
                    OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET RESULT_VARIABLE TNFS_GIT_TAG_RC)
    execute_process(COMMAND ${GIT_EXECUTABLE} rev-parse --short HEAD
                    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} OUTPUT_VARIABLE TNFS_GIT_HASH
                    OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if(NOT TNFS_GIT_TAG_RC EQUAL 0)
        set(TNFS_GIT_TAG "")
    endif()
endif()
tnfs_version_pick(TNFS_VERSION "${TNFS_RELEASE}" "${TNFS_GIT_TAG}" "${TNFS_GIT_HASH}" "${PROJECT_VERSION}" "${TNFS_VERSION_OVERRIDE}")
# The update test (Build Test's update_test, the check-app-update-infra and nightly-checks workflows): a RELEASE configuration that stamps an OLD version (0.0.1-updatetest: a pre-release the API takes as it is, so its checks and events carry a version the totals can filter), so that the
# real update check, which release builds do, finds the live latest release newer and shows the notice. Never set by a release workflow, and never on a
# tagged commit (a tag is a release: its version is the tag's). TNFS_UPDATE_TEST also lets the game read TNFS_UPDATE_API_BASE (the tests' own server).
set(TNFS_UPDATE_TEST_VERSION "" CACHE STRING "update test builds only: the old version a release configuration stamps, MAJOR.MINOR.PATCH")
if(TNFS_UPDATE_TEST_VERSION)
    if(NOT TNFS_RELEASE)
        message(FATAL_ERROR "TNFS_UPDATE_TEST_VERSION needs TNFS_RELEASE=ON: the update test is of the release configuration")
    endif()
    if(TNFS_GIT_TAG_RC EQUAL 0 AND TNFS_GIT_TAG)
        message(FATAL_ERROR "TNFS_UPDATE_TEST_VERSION on a tagged commit (${TNFS_GIT_TAG}): a tag is a release, never an update test")
    endif()
    if(NOT TNFS_UPDATE_TEST_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
        message(FATAL_ERROR "TNFS_UPDATE_TEST_VERSION '${TNFS_UPDATE_TEST_VERSION}' is not MAJOR.MINOR.PATCH")
    endif()
    set(TNFS_VERSION "${TNFS_UPDATE_TEST_VERSION}-updatetest")
    add_compile_definitions(TNFS_UPDATE_TEST=1)
    message(STATUS "UPDATE TEST BUILD: stamped ${TNFS_VERSION}, not for release")
endif()
# The version goes into a C string and the update check's SemVer order: MAJOR.MINOR.PATCH[-pre][+build], plain.
if(NOT TNFS_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+(-[0-9A-Za-z.]+)?(\\+[0-9A-Za-z.]+)?$")
    message(FATAL_ERROR "TNFS_VERSION '${TNFS_VERSION}' is not MAJOR.MINOR.PATCH[-pre][+build]")
endif()
string(REGEX REPLACE "[-+].*$" "" TNFS_VERSION_CORE "${TNFS_VERSION}")
if(NOT TNFS_VERSION_CORE VERSION_EQUAL PROJECT_VERSION AND NOT TNFS_UPDATE_TEST_VERSION)
    if(TNFS_RELEASE)
        message(FATAL_ERROR "version ${TNFS_VERSION} (tag) and project(VERSION ${PROJECT_VERSION}) disagree: bump project()")
    else()
        message(WARNING "version ${TNFS_VERSION} (tag) and project(VERSION ${PROJECT_VERSION}) disagree")
    endif()
endif()
message(STATUS "tnfs version: ${TNFS_VERSION}")
configure_file(${CMAKE_SOURCE_DIR}/game/tnfs_version.h.in ${CMAKE_BINARY_DIR}/generated/tnfs_version.h @ONLY)
# The text with the commit's hash is in this one file (tnfs_game_logic): a new commit recompiles it, not the dozens of files that include the header.
configure_file(${CMAKE_SOURCE_DIR}/game/tnfs_version.c.in ${CMAKE_BINARY_DIR}/generated/tnfs_version.c @ONLY)

# ctest labels (the end of this file) need each test's command, which CMake does not let a script read back: this wrapper keeps it
# beside the test and registers the test exactly as before.
function(add_test)
    cmake_parse_arguments(PARSE_ARGV 0 T "" "NAME;WORKING_DIRECTORY" "COMMAND;CONFIGURATIONS")
    if(T_NAME)
        set_property(GLOBAL PROPERTY "TNFS_TESTCMD_${T_NAME}" "${T_COMMAND}")
    endif()
    set(args "")   # every argument as it came, an empty one too (migration_acceptance passes "")
    math(EXPR last "${ARGC} - 1")
    foreach(i RANGE ${last})
        string(APPEND args " [==[${ARGV${i}}]==]")
    endforeach()
    cmake_language(EVAL CODE "_add_test(${args})")
endfunction()

# Release builds (the packaged app) never look in the source tree for data.
option(TNFS_RELEASE "Build for distribution: no source-tree data fallbacks" OFF)
option(TNFS_PROBES "Build the exe-comparison probes (their sources are not in this repository)" OFF)

# ccache, when there is one, caches the compiles of a cold build dir (a new worktree, a recreated dir). Off with -DTNFS_CCACHE=OFF; a launcher the caller already gave
# (-DCMAKE_C_COMPILER_LAUNCHER) is kept; the emscripten build is left alone. An ASan (Debug, -g) dir only hits across dirs with ccache's `hash_dir = false` (docs/building.md).
option(TNFS_CCACHE "Use ccache as the compiler launcher when it is found" ON)
if(TNFS_CCACHE AND NOT EMSCRIPTEN)
    find_program(CCACHE_PROGRAM ccache)
    if(CCACHE_PROGRAM)
        foreach(lang C CXX)
            if(NOT DEFINED CMAKE_${lang}_COMPILER_LAUNCHER)
                set(CMAKE_${lang}_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
            endif()
        endforeach()
        message(STATUS "ccache: ${CCACHE_PROGRAM} (-DTNFS_CCACHE=OFF turns it off)")
    endif()
endif()

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# The same results on every machine: arm64 compilers fuse a*b+c into one rounding by default and baseline x86-64 does not (Coastal 1's dawn light was another on
# Apple Silicon, and a generated track's bytes before it; tests/track_light_fingerprint.txt). Off for every file; x86-64 builds have no fused instructions either way.
if(NOT MSVC)
    add_compile_options(-ffp-contract=off)
endif()

if(WIN32)   # MinGW's strict C99 hides M_PI and the POSIX calls the sources use: core/win_posix.h puts them back in front of every C file
    add_compile_definitions(_USE_MATH_DEFINES __USE_MINGW_ANSI_STDIO=1)   # (the latter: printf with %zu, as the C99 the code is)
    add_compile_options("$<$<COMPILE_LANGUAGE:C>:-include${CMAKE_SOURCE_DIR}/core/win_posix.h>")
endif()
if(UNIX AND NOT APPLE)   # glibc's strict C99 hides the POSIX and BSD calls the sources use (lstat, mkdtemp, strdup, setenv, nftw, PATH_MAX, M_PI): macOS shows them
    add_compile_definitions(_DEFAULT_SOURCE= _XOPEN_SOURCE=700 _ISOC11_SOURCE)   # (the first empty, as the files that define it themselves; the last: timespec_get)
    link_libraries(m)   # libm for every target (sqrt in the editor): macOS links it with libc
endif()

if(MSVC)
    set(TNFS_WARNINGS /W4)
else()
    set(TNFS_WARNINGS -Wall -Wextra -Wpedantic)
    if(CMAKE_C_COMPILER_ID STREQUAL "GNU")   # gcc (Linux, MinGW): checks that clang (the macOS gate) does not have or reads differently, and that flag correct code: snprintf truncation guesses (cut names are handled or harmless), the pointer-to-array qualifier rule of C before C23 and function pointers to void* (SDL, dlsym), and the optimizer-based ones; each site read on Linux and Windows, none found wrong. -Wrestrict stays on
        list(APPEND TNFS_WARNINGS -Wno-format-truncation -Wno-pedantic -Wno-enum-compare -Wno-missing-braces -Wno-maybe-uninitialized
                -Wno-stringop-truncation -Wno-array-bounds -Wno-dangling-pointer -Wno-type-limits -Wno-sign-compare)
        if(CMAKE_C_COMPILER_VERSION VERSION_LESS 9)   # gcc 8 (the handheld zip's build, tools/build_linux_old.sh) warns on a designated initializer that leaves fields out, which C zeroes
            list(APPEND TNFS_WARNINGS -Wno-missing-field-initializers)
        endif()
    endif()
    if(WIN32)   # MinGW only: its printf attribute is the msvcrt's (%zu), and variables only the POSIX code reads
        list(APPEND TNFS_WARNINGS -Wno-format -Wno-format-extra-args -Wno-unused-but-set-variable)
    endif()
endif()

# the encrypted games' primitives and the Ed25519 of the catalogue's index, vendored unmodified (third_party/README.md): no warning flags of ours
add_library(monocypher STATIC third_party/monocypher/monocypher.c third_party/monocypher/monocypher-ed25519.c)
target_include_directories(monocypher PUBLIC third_party/monocypher)

# Platform-independent game code: file formats today, recovered game logic later.
add_library(tnfs_core STATIC
    core/live/live_frame.c
    core/live/live_shm.c
    core/live/live_wire.c
    core/formats/bnk.c
    core/formats/bnk_exchange.c
    core/formats/chunk.c
    core/formats/doc.c
    core/formats/ffn.c
    core/formats/ico.c
    core/formats/fileset.c
    core/formats/fixed_record.c
    core/formats/fsh.c
    core/formats/mesh.c
    core/formats/mesh_build.c
    core/formats/shpi_build.c
    core/formats/fam_image.c
    core/formats/fam_build.c
    core/formats/fam_spec.c
    core/formats/cfm_build.c
    core/formats/obj_read.c
    core/formats/track_object.c
    core/formats/car_steer.c
    core/formats/car_check.c
    core/formats/car_brake_lamp.c
    core/formats/car_texture.c
    core/formats/car_import.c
    core/formats/car_kit.c
    core/formats/car_import_bank.c
    core/formats/car_import_mesh.c
    core/formats/car_import_palette.c
    core/formats/car_import_tables.c
    core/formats/car_import_wheels.c
    core/formats/car_wheel_art.c
    core/formats/car_wheel_set.c
    core/formats/car_resize.c
    core/formats/car_texture_add.c
    core/formats/mesh_blender.c
    core/formats/mesh_exchange.c
    core/formats/modpath.c
    core/formats/path_case.c
    core/formats/mod_check.c
    core/formats/light_points.c
    core/formats/mod_ini.c
    core/formats/car_pipes.c
    core/formats/car_popup.c
    core/formats/radar_box.c
    core/formats/speed_digits.c
    core/formats/radar_dash.c
    core/formats/mod_expand.c
    core/formats/cd_files.c
    core/formats/edition_ini.c
    core/formats/tournament_ini.c
    core/formats/stock_content.c
    core/formats/mod_install.c
    core/formats/pbs.c
    core/formats/patch.c
    core/formats/sha256.c
    core/formats/psx_bigf.c
    core/formats/psx_vag.c
    core/formats/gt2_cars.c
    core/formats/nfs2.c
    core/formats/od1.c
    core/formats/od1_bank.c
    core/formats/od1_dash.c
    core/formats/od1_cockpit.c
    core/formats/cockpit_make.c
    core/formats/wide_dash.c
    core/formats/wiper_points.c
    core/formats/dash_spec.c
    core/formats/nfs3_dash.c
    core/formats/hs_dash.c
    core/formats/nfs2_dash.c
    core/formats/od1_mesh.c
    core/formats/nfs2_geo.c
    core/formats/nfs2_model.c core/formats/nfs2_physics.c core/formats/race_record.c
    core/formats/nfs3.c
    core/formats/glass_bake.c
    core/formats/nfs3_model.c
    core/formats/nfs3_fedata.c
    core/formats/nfs3_physics.c
    core/formats/nfs3_sound.c
    core/formats/gt2_vol.c
    core/formats/gt2_model.c
    core/formats/gt2_car_model.c
    core/formats/gt2_sound.c
    core/formats/gt2_physics.c
    core/formats/pbs_fields.c
    core/formats/limits.c
    core/formats/pdn.c
    core/formats/car_ai.c
    core/formats/crc32.c
    core/formats/png.c
    core/formats/card_art.c
    core/formats/zip.c
    core/formats/record_exchange.c
    core/formats/resource_exchange.c
    core/formats/shpi_exchange.c
    core/formats/slots.c
    core/formats/car_box.c
    core/formats/car_real_size.c
    core/formats/car_piece.c
    core/formats/cockpit_bank.c
    core/formats/track_piece.c
    core/formats/showcase_tint.c
    core/formats/table_exchange.c
    core/formats/tri.c
    core/update/update_check.c
    core/update/usage.c
    core/catalogue/catalogue_index.c
    core/catalogue/catalogue_record.c
    core/catalogue/catalogue_sig.c
    core/iso/iso9660.c
    core/formats/tri_exchange.c
    core/formats/track_dress.c
    core/formats/track_gen.c
    core/formats/fmm.c
    core/formats/nfs3_frd.c
    core/formats/nfs3_marks.c
    core/formats/nfs3_objects.c
    core/formats/nfs2_art.c
    core/formats/nfs2_road.c
    core/formats/nfs2_trk.c
    core/formats/nfs2_objects.c
    core/formats/nfs2_pick.c
    core/formats/nfs2_place.c
    core/formats/hs_road.c core/formats/hs_terrain.c core/formats/hs_banks.c
    core/formats/nfs3_road.c
    core/formats/nfs3_sky.c
    core/formats/nfs3_surface.c
    core/formats/track_scenery.c
    core/formats/track_trace_sides.c
    core/formats/track_trace_bank.c
    core/formats/track_trace_lanes.c
    core/formats/track_trace_height.c
    core/formats/track_trace_fence.c
    core/formats/track_trace_stretch.c
    core/formats/track_trace_strip.c
    core/formats/track_trace.c
    core/formats/track_trace_keys.c
    core/formats/fixed_math.c
    core/raster/checker.c
    core/raster/flat.c
    core/raster/flat_edge.c
    core/raster/flat_scan.c
    core/raster/object3d.c
    core/raster/picture_palette.c
    core/raster/object_mappers.c
    core/raster/palette_match.c
    core/raster/quad.c
    core/raster/raster_record.c
    core/raster/quad_tri.c
    core/raster/view.c
    core/raster/car_pose.c
    core/raster/orbit.c
    core/raster/car_shine.c
    core/raster/car_tones.c
    core/raster/car_envmap.c
    core/raster/shine_draw.c
    core/raster/shine_class.c
    core/raster/shine_pass.c
    core/raster/car_scene.c
    core/formats/shape_bank.c
    core/formats/car_mask_codec.c
    core/formats/psd_read.c
    core/formats/psd_mask.c
    core/formats/psd_write.c
    core/formats/kit_textures.c
    core/formats/dash_png.c
    core/formats/car_paint.c
    core/formats/car_repaint.c
    core/formats/car_bank_walk.c
    core/formats/car_livery_pass.c
    core/formats/lamp_emissive.c
    core/formats/police_flash.c
    core/formats/palette_tint.c
    core/formats/car_night.c
    core/formats/night_tone.c
    core/formats/track_frame.c
    core/formats/road_reshape.c
    core/formats/road_reshape_splice.c
    core/formats/road_path.c
    core/formats/road_redraw.c
    core/formats/track_template.c
    core/formats/tri_reverse.c
    core/formats/tri_upgrade.c
    core/formats/tri_write.c
    core/formats/tsv.c
    core/formats/validate.c
    core/formats/validate_misc.c
    core/formats/validate_track.c
    core/formats/wav.c
    core/formats/engine_wav.c
    core/formats/qfs.c
    core/formats/qfs_btree.c
    core/formats/qfs_encode.c
    core/formats/qfs_huffman.c
    core/formats/qfs_inplace.c
    core/formats/qfs_refpack.c
)
target_include_directories(tnfs_core PUBLIC core)
# the race cars' facts (stock_content.c) are data: the text file goes into the program as bytes, a value changes in that file alone
file(READ "${CMAKE_SOURCE_DIR}/data/car_facts.txt" TNFS_CAR_FACTS_HEX HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," TNFS_CAR_FACTS_BYTES "${TNFS_CAR_FACTS_HEX}")
file(WRITE "${CMAKE_BINARY_DIR}/generated/car_facts.inc" "${TNFS_CAR_FACTS_BYTES}0x00\n")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/data/car_facts.txt")
target_include_directories(tnfs_core PRIVATE ${CMAKE_BINARY_DIR}/generated)
target_link_libraries(tnfs_core PUBLIC monocypher)
if(UNIX)
    target_link_libraries(tnfs_core PUBLIC m)   # track_gen
    if(NOT APPLE)
        target_link_libraries(tnfs_core PUBLIC rt)   # shm_open (core/live/live_shm.c) on a glibc before 2.34
    endif()
endif()
target_compile_options(tnfs_core PRIVATE ${TNFS_WARNINGS})

# The recovered game logic: platform-independent, links no SDL.
add_library(tnfs_game_logic STATIC
    launcher/handheld.c   # the game opens full screen on a handheld, as the Manager does (platform_sdl3.c)
    game/frontend/best_times.c
    game/frontend/link_banner.c
    game/frontend/link_mode.c
    game/frontend/best_times_pages.c
    game/frontend/record_conditions.c
    game/frontend/cheat_code.c
    game/frontend/config_dat.c
    game/frontend/extras_apply.c
    game/frontend/extras_menu.c
    game/frontend/extras_menu_draw.c
    game/sys/close_ask.c
    game/frontend/control_central_art.c
    game/frontend/disk_room.c
    game/frontend/file_list.c
    game/frontend/frame_bench.c
    game/frontend/frontend_loop.c
    game/frontend/game_file.c
    game/frontend/game_list.c
    game/frontend/replay_label.c
    game/frontend/game_mode.c
    game/frontend/intro.c
    game/frontend/intro_glue.c
    game/frontend/key_capture.c
    game/frontend/load_save.c
    game/frontend/options_menu.c
    game/frontend/check_options.c
    game/frontend/chat.c
    game/frontend/pad_keyboard_glue.c
    game/frontend/showcase.c
    game/frontend/net_setup.c
    game/frontend/showcase_variants.c
    game/frontend/showcase_pages.c
    game/frontend/showcase_figures.c
    game/frontend/credits.c
    game/frontend/controls_menu.c
    game/frontend/audio_menu.c
    game/frontend/audio_slider.c
    game/frontend/graphics_menu.c
    game/frontend/graphics_plus.c
    game/frontend/graphics_own.c
    game/frontend/config_bgnd.c
    game/frontend/title_art.c
    game/frontend/item_art.c
    game/frontend/page_arrows.c
    game/frontend/ui_kit.c
    game/frontend/pad_keyboard.c
    game/frontend/pad_keyboard_draw.c
    game/frontend/pad_keyboard_input.c
    game/sys/port_log.c
    game/sys/log_path.c
    game/frontend/controls_plus.c
    game/frontend/controls_plus_draw.c
    game/frontend/records_route.c
    game/frontend/records_glue.c
    game/frontend/records_import.c
    game/frontend/load_save2.c
    game/frontend/net_journey.c
    game/frontend/net_return.c
    game/frontend/net_others.c
    game/frontend/net_texts.c
    game/frontend/net_tile_art.c
    game/frontend/addr_entry.c game/frontend/addr_box.c
    game/frontend/net_address_saved.c
    game/frontend/join_form.c
    game/frontend/join_connect.c
    game/frontend/join_screen.c
    game/frontend/host_screen.c
    game/frontend/host_glue.c
    game/frontend/join_glue.c
    game/frontend/host_port.c
    game/frontend/net_tiles.c
    game/frontend/net_host.c
    game/frontend/central.c
    game/frontend/central_banner.c
    game/frontend/boot_screen.c
    game/frontend/boot_screen_glue.c
    game/frontend/screen_hold.c
    game/frontend/boot_relief.c
    game/frontend/boot_relief_glue.c
    game/frontend/boot_relief_ops.c
    game/frontend/boot_quant.c
    game/frontend/credits_pages.c
    game/frontend/credits_pages_glue.c
    game/frontend/credits_pages_draw.c
    game/frontend/credits_relief.c
    game/frontend/version_footer.c
    game/frontend/central_follow.c
    game/frontend/central_draw.c
    game/frontend/central_invite.c
    game/frontend/central_select.c
    game/frontend/car_list.c
    game/sys/content_rows.c
    game/frontend/track_list.c
    game/frontend/track_pick.c
    game/frontend/car_pick.c
    game/frontend/picture_palette.c
    game/frontend/added_card.c
    game/frontend/added_card_glue.c
    game/frontend/text_wrap.c
    game/frontend/added_gallery.c
    game/frontend/added_gallery_run.c
    game/frontend/car_records.c
    game/frontend/car_records_view.c
    game/frontend/car_records_screen.c
    game/frontend/gallery_layout.c
    game/frontend/gallery_photo.c
    game/frontend/warrior_page.c
    game/frontend/lunar_art.c
    game/frontend/added_best_art.c
    game/frontend/lunar_art_title.c
    game/frontend/lunar_card.c
    game/frontend/lunar_pause.c
    game/frontend/pause_map.c
    game/frontend/lunar_art_glue.c
    game/frontend/car_figures.c
    game/frontend/added_gallery_glue.c
    game/frontend/added_gallery_draw.c
    game/frontend/added_gallery_setup.c
    game/frontend/gallery_label.c
    game/frontend/mech_figures.c
    game/frontend/added_gallery_tints.c
    game/frontend/added_card_text.c
    game/frontend/content_dialog_glue.c
    game/sys/car_looks.c
    game/frontend/central_keys.c
    game/frontend/key_name.c
    game/frontend/menu_race.c
    game/frontend/menu_sound.c
    game/frontend/message_banner.c
    game/frontend/name_box.c
    game/frontend/number_field.c
    game/frontend/palette_put.c
    game/frontend/race_settings.c
    game/frontend/random_pick.c
    game/frontend/record_check.c
    game/frontend/replay_box.c
    game/frontend/results_screen.c
    game/frontend/best_totals_screen.c
    game/frontend/track_results.c
    game/frontend/lap_times.c
    game/frontend/circuit_results.c
    game/frontend/save_box.c
    game/frontend/save_files.c
    game/frontend/screen_clear.c
    game/frontend/screen_show.c
    game/frontend/standings.c
    game/frontend/stat_text.c
    game/frontend/text_box.c
    game/frontend/text_entry.c
    game/frontend/text_fit.c
    game/frontend/tgv.c
    game/frontend/tgv_frame.c
    game/frontend/tgv_player.c
    game/frontend/tgv_wide.c
    game/frontend/title.c
    game/frontend/track_select.c
    game/frontend/track_select_draw.c
    game/frontend/track_page.c
    game/frontend/track_page_row.c
    game/frontend/track_page_layout.c
    game/frontend/track_page_glue.c
    game/frontend/tournament.c
    game/frontend/tournament_cup.c
    game/frontend/tournament_pick.c
    game/frontend/tournament_variants.c
    game/frontend/cop_stop.c
    game/frontend/win_movie.c
    game/frontend/after_race.c
    game/frontend/next_segment.c
    game/frontend/wide_field.c
    game/frontend/yes_no_box.c
    game/gfx/blit.c
    game/gfx/clip.c
    game/gfx/inverse_map.c
    game/gfx/needle.c
    game/race/car_draw.c
    game/race/car_drive.c
    game/race/car_engine.c
    game/race/car_gearbox.c
    game/race/car_grip.c
    game/race/car_physics.c
    game/race/ai_lanes.c
    game/race/ai_police.c
    game/race/pursuit.c
    game/race/roadblock.c
    game/race/helicopter.c
    game/race/spikes.c
    game/race/police_radio.c
    game/race/helicopter_sound.c
    game/race/ai_manager.c
    game/race/ai_manager_tick.c
    game/race/car_progress.c
    game/race/car_road.c
    game/race/car_scenery.c
    game/race/car_setup.c
    game/race/car_load.c
    game/race/car_registry.c
    game/race/police_look.c
    game/race/race_replay_police.c
    game/race/race_replay_more.c
    game/sys/car_pieces.c
    game/sys/car_pipes_of.c
    game/sys/car_popup_of.c
    game/sys/car_radar_of.c
    game/sys/track_registry.c
    game/sys/track_pieces.c
    game/sys/race_records_added.c
    game/sys/race_records_tracks.c
    game/sys/race_records_merge.c
    game/race/car_body.c
    game/race/car_crash.c
    game/race/car_crash_tick.c
    game/race/crash_trail.c
    game/race/car_tag.c
    game/race/input_queue.c
    game/race/fine_queue.c
    game/race/race_replay_fine.c
    game/race/race_screen.c
    game/race/race_draw_setup.c
    game/race/car_draw_setup.c
    game/race/race_enter.c
    game/race/race_teardown.c
    game/audio/sound_mix.c
    game/audio/thunder.c
    game/audio/give_way.c
    game/audio/wet_roll.c
    game/audio/lunar_speech.c
    game/audio/splash.c
    game/audio/rain_bus.c
    game/audio/hush.c
    game/race/rain_roll.c
    game/race/rain_cars.c
    game/race/wrong_way.c
    game/race/snow_roll.c
    game/race/weather_snow.c
    game/audio/sound_channel.c
    game/audio/sound_driver.c
    game/audio/sound_queue.c
    game/audio/sound_bank.c
    game/audio/sound_adpcm.c
    game/audio/sound_stream.c
    game/audio/music_reader.c
    game/race/race_music.c
    game/race/mouse_steer.c
    game/race/input_read.c
    game/race/input_setup.c
    game/race/input_tick.c
    game/race/race_keys.c
    game/race/start_keys.c
    game/race/race_detail.c
    game/race/race_loop.c
    game/race/race_timer.c
    game/race/race_replay.c
    game/race/race_replay_seek.c
    game/race/race_replay_cuts.c
    game/race/race_replay_file.c
    game/race/race_replay_image.c
    game/race/session_rules.c
    game/race/lobby_rules.c
    game/race/race_view_pick.c
    game/race/replay_panel.c
    game/race/replay_bare.c
    game/race/dash_controls.c
    game/race/car_body_draw.c
    game/race/car_lights.c
    game/race/lamp_flare.c
    game/viewer/shade_fit.c
    game/race/car_render.c
    game/race/rigid_boxes.c
    game/race/car_collide.c
    game/race/race_contacts.c
    game/race/race_finish.c
    game/race/race_camera.c
    game/race/race_forces.c
    game/race/wheel_forces.c
    game/race/tach_dim.c
    game/race/wheel_front.c
    game/race/race_length.c
    game/race/race_results.c
    game/race/race_view.c
    game/race/race_chase.c
    game/race/follow_yaw.c
    game/race/race_follow.c
    game/race/ghost.c
    game/race/race_splits.c
    game/race/ai_model.c
    game/race/ai_parked.c
    game/race/ai_spun.c
    game/race/ai_setup.c
    game/race/ai_zones.c
    game/race/car_held.c
    game/race/rigid_body.c
    game/race/car_control.c
    game/race/analog_pad.c
    game/race/ai_drive.c
    game/race/ai_grip.c
    game/race/race_sim.c
    game/sys/rigid_math.c
    game/race/car_tyres.c
    game/race/car_vertical.c
    game/race/car_walls.c
    game/race/car_model.c
    game/race/car_livery.c
    game/race/car_variant.c
    game/race/car_mask.c
    game/race/track_mask.c
    game/race/dash_mask.c
    game/race/dash_nose.c
    game/race/dash_color.c
    game/sys/data_path.c
    game/sys/mod_generation.c
    game/sys/catalogue_used.c
    game/sys/edition_file.c
    game/sys/tournament_file.c
    game/sys/tournament_store.c
    game/sys/tournament_progress.c
    game/sys/series_game.c
    game/sys/edition.c
    game/sys/edition_store.c
    game/sys/edition_list.c
    game/frontend/mode_choices.c
    game/sys/mod_set.c
    game/sys/mod_set_places.c
    game/sys/mod_store.c
    game/sys/mod_export.c
    game/sys/mod_commands.c
    game/sys/art_cache.c
    game/sys/piece_print.c
    game/sys/data_check.c
    game/sys/exe_builds.c
    game/sys/file_url.c
    game/sys/data_manifest.c
    game/exe/exe_image.c
    game/exe/exe_tables.c
    game/exe/exe_tables_menu.c
    game/exe/exe_tables_config.c
    game/exe/exe_tables_ai.c
    game/exe/exe_tables_split.c
    game/exe/exe_tables_view.c
    game/exe/exe_tables_track.c
    game/sys/data_copy.c
    game/sys/data_root.c
    game/race/car_shine.c
    game/race/car_envmap.c
    game/race/track_node_light.c
    game/race/light_field.c
    game/race/track_shade.c
    game/race/light_field_sky.c
    game/race/light_synth.c
    game/race/track_light_file.c
    game/race/track_light_find.c
    game/race/track_light_mirror.c
    game/race/track_light_fingerprint.c
    game/race/track_light_track.c
    game/race/portal_faces.c
    game/race/terrain_light.c
    game/race/headlight_pool.c
    game/race/street_lamp.c
    game/race/tunnel_lamps.c
    game/race/light_field_list.c
    game/race/window_lights.c
    game/race/reflector.c
    game/race/spray_tint.c
    game/race/wiper.c
    game/race/finish_gate_light.c
    game/race/tunnel_lamp_textures.c
    game/race/police_lights.c
    game/race/popup_lamps.c
    game/race/psx_lgs.c
    game/race/psx_lgt.c
    game/race/light_cache.c
    game/race/light_tint.c
    game/race/psx_sky.c
    game/race/psx_sky_bitmap.c
    game/race/car_wheels.c
    game/race/race_grid.c
    game/race/race_models.c
    game/race/single_rival.c
    game/race/race_listener.c
    game/race/race_sound.c
    game/race/race_sound_engine.c
    game/race/race_sound_tyres.c
    game/race/race_sound_others.c
    game/race/race_sound_music.c
    game/race/race_palette.c
    game/race/car_colours.c
    game/race/dash_art.c
    game/race/dash_load.c
    game/race/hud_colours.c
    game/race/hud_frame.c
    game/race/cockpit.c
    game/race/cockpit_colours.c
    game/race/cockpit_load.c
    game/race/cockpit_draw.c
    game/race/cockpit_frame.c
    game/race/race_panel.c
    game/race/mirror_sky.c
    game/race/mirror_scene.c
    game/race/car_shadow.c
    game/race/skid_marks.c
    game/race/row_cars.c
    game/race/tyre_smoke.c
    game/race/tv_camera.c
    game/race/tv_sight.c
    game/race/tv_label.c
    game/race/puffs.c
    game/race/track_step.c
    game/gfx/shape_flip.c
    game/gfx/thick_line.c
    game/gfx/sprite_scaled.c
    game/gfx/sky_behind.c
    game/race/cockpit_teardown.c
    game/race/cockpit_redraw.c
    game/race/hud.c
    game/race/hud_keys.c
    game/race/hud_cycle.c
    game/race/hud_mask.c
    game/race/hud_map.c
    game/viewer/map_disc.c
    game/viewer/replay_vhs.c
    game/race/hud_needle.c
    game/race/hud_redraw.c
    game/race/race_menu.c
    game/race/race_net.c
    game/race/race_net_receive.c
    game/race/race_net_setup.c
    game/race/horizon.c
    game/race/sky_stretch.c
    game/race/model_draw.c
    game/race/race_state.c
    game/race/sky_ring.c
    game/race/weather.c
    game/race/wet_zones.c
    game/viewer/wet_zones_load.c
    game/race/rain_spray.c
    game/race/spray_pace.c
    game/race/track_art.c
    game/race/track_palette_repair.c
    game/race/track_build.c
    game/race/track_cache.c
    game/race/race_schedule.c
    game/race/race_link.c
    game/race/drive_clock.c
    game/race/race_frame.c
    game/race/race_pointer.c
    game/race/race_tick.c
    game/race/frame_draw.c
    game/race/race_run.c
    game/race/race_session.c
    game/race/race_from_menu.c
    game/net/net_session.c
    game/net/net_queue.c
    game/net/net_packet.c
    game/net/net_packet_open.c
    game/net/net_request.c
    game/net/net_service.c
    game/net/net_server.c
    game/net/net_address.c
    game/net/net_invite.c
    game/net/net_random.c
    game/net/net_seal.c
    game/net/net_seal_peers.c
    game/net/net_host_list.c
    game/net/net_ask_limit.c
    game/net/net_link.c
    game/net/net_udp.c
    game/net/net_udp_log.c
    game/net/net_udp_service.c
    game/net/net_runtime.c
    game/net/net_room_wait.c
    game/net/net_protocol.c
    game/race/race_net_services.c
    game/race/race_net_players.c
    game/race/race_net_games.c
    game/race/replay_controls.c
    game/race/track_far.c
    game/race/track_fence.c
    game/race/track_wall.c
    game/race/track_near.c
    game/race/track_object_draw.c
    game/race/track_draw.c
    game/race/track_geometry.c
    game/race/track_fam.c
    game/race/lunar_springs.c
    game/race/difficulty.c
    game/race/track_gravity.c
    game/race/rally_gravel.c
    game/race/track_traits.c
    game/race/dust_trail.c
    game/race/fam_mirror.c
    game/race/track_info.c
    game/race/track_object_walk.c
    game/race/track_objects.c
    game/race/track_render.c
    game/sys/inverse_load.c
    game/sys/key_codes.c
    game/sys/joystick.c
    game/sys/joy_options.c
    game/sys/joy_start.c
    game/sys/joy_pad.c
    game/sys/analog_steer.c
    game/sys/steer_curve.c
    game/sys/joy_calibrate.c
    game/sys/hot_key.c
    game/sys/key_latch.c
    game/sys/page_keys.c
    game/sys/menu_key.c
    game/sys/palette.c
    game/sys/text_soft.c
    game/sys/port_settings.c
    game/sys/port_settings_store.c
    game/sys/port_follow.c
    game/sys/port_settings_scene.c
    game/sys/port_settings_effects.c
    game/sys/port_old_files.c
    game/sys/port_profile.c
    game/sys/first_profile.c
    game/sys/first_run_flow.c
    game/sys/manager_start.c
    game/sys/appimage_menu.c
    game/sys/dialog_text.c
    game/sys/free_laps.c
    game/sys/reverse_track.c
    game/sys/port_extras.c
    game/sys/port_stats.c
    game/sys/port_usage.c
    game/sys/usage_run.c
    game/sys/usage_counts.c
    game/frontend/usage_race.c
    game/viewer/drive_told.c
    game/sys/port_icon.c
    game/sys/port_icon_ours.c
    game/sys/control_banks.c
    game/sys/port_controls.c
    game/sys/race_records.c
    game/sys/control_map.c
    game/sys/pointer_state.c
    game/viewer/screen_layout.c
    game/viewer/dash_box.c
    game/viewer/drive_livery.c
    game/viewer/drive_skin.c
    game/viewer/drive_lamps.c
    game/viewer/reflect_pass.c
    game/viewer/street_halo.c
    game/viewer/spray_v4_switch.c
    game/viewer/halo_track.c
    game/viewer/car_lamp_halo.c
    game/viewer/flare_map.c
    game/viewer/weather_sky.c
    game/viewer/weather_hooks.c
    game/viewer/weather_rain.c
    game/viewer/drive_light.c
    game/viewer/mouth_ratio.c
    game/viewer/drive_shade.c
    game/viewer/drive_light_sky.c
    game/viewer/drive_light_night.c
    game/viewer/drive_light_tunnel_lamps.c
    game/viewer/drive_light_edit_text.c
    game/viewer/class_overlay.c
    game/viewer/class_cache.c
    game/sys/backdrop.c
    game/frontend/variant_rule.c
    game/frontend/unlock_level.c
    game/frontend/edition_rules.c
    game/frontend/card_marks.c
    game/frontend/card_overlay.c
    game/sys/resource.c
    ${CMAKE_BINARY_DIR}/generated/tnfs_version.c
)
target_include_directories(tnfs_game_logic PUBLIC game . ${CMAKE_BINARY_DIR}/generated)
if(NOT TNFS_RELEASE)
    target_compile_definitions(tnfs_game_logic PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")   # car_mask.c: the source tree's data/car_masks
endif()
target_link_libraries(tnfs_game_logic PUBLIC tnfs_core)
target_sources(tnfs_game_logic PRIVATE game/exe/exe_tables_store.c)   # the exe's tables live here, filled at start-up (game/exe/exe_tables.h)
target_compile_options(tnfs_game_logic PRIVATE ${TNFS_WARNINGS})
# The recovered game code keeps the original's 32-bit wraparound arithmetic.
if(NOT MSVC)
    target_compile_options(tnfs_game_logic PRIVATE -fwrapv)
    # fixed_math moved to core and keeps the same wraparound arithmetic (a negative remainder << 16 in fx_div)
    set_source_files_properties(core/formats/fixed_math.c core/formats/shape_bank.c core/formats/car_mask_codec.c core/formats/car_paint.c core/formats/car_repaint.c core/formats/car_bank_walk.c core/formats/car_livery_pass.c core/formats/lamp_emissive.c core/formats/police_flash.c core/formats/palette_tint.c core/raster/flat.c core/raster/flat_edge.c core/raster/flat_scan.c core/raster/object3d.c core/raster/object_mappers.c core/raster/palette_match.c core/raster/quad.c core/raster/raster_record.c core/raster/quad_tri.c core/raster/view.c core/raster/car_pose.c core/raster/orbit.c core/raster/car_scene.c core/raster/car_shine.c core/raster/car_tones.c core/raster/car_envmap.c core/raster/shine_draw.c core/raster/shine_class.c core/raster/shine_pass.c PROPERTIES COMPILE_OPTIONS -fwrapv)
    # (the classic rasterizer, core/raster, was game code: the same arithmetic)
endif()
# The system's sockets, clock and random source (game/net/net_sock.h): apart from the logic, so the network tests can link an in-memory socket instead.
# tnfs_game is the two: what the game and the other tests link.
add_library(tnfs_net_os STATIC game/net/net_sock_os.c)
target_include_directories(tnfs_net_os PRIVATE game . ${CMAKE_BINARY_DIR}/generated)
target_compile_options(tnfs_net_os PRIVATE ${TNFS_WARNINGS})
if(WIN32)   # the sockets and the adapters' list; BCryptGenRandom
    target_link_libraries(tnfs_net_os PUBLIC ws2_32 iphlpapi bcrypt)
endif()
add_library(tnfs_game INTERFACE)
target_link_libraries(tnfs_game INTERFACE tnfs_game_logic tnfs_net_os)
if(WIN32)   # timeBeginPeriod: game/platform/sdl3/platform_priority_sdl3.c is in every target that links the SDL3 platform
    target_link_libraries(tnfs_game INTERFACE winmm)
endif()
# The boot picture's relief is relaxed in floating point at every start (boot_relief_ops.c): about 0.6 s in a release build, 6 s in an unoptimised sanitizer
# build, and 25 s on a loaded test machine, before every walk's first screen. A sanitizer build optimises those two files and keeps their checks.
if(CMAKE_C_FLAGS MATCHES "-fsanitize" AND NOT MSVC)
    set_source_files_properties(game/frontend/boot_relief.c game/frontend/boot_relief_ops.c PROPERTIES COMPILE_OPTIONS "-O2")
endif()

set(TNFS_SDL3_PLATFORM
    game/platform/sdl3/platform_sdl3.c
    game/platform/sdl3/platform_audio_sdl3.c
    game/platform/sdl3/platform_input_sdl3.c
    game/platform/sdl3/platform_mods_sdl3.c
    game/platform/sdl3/platform_user_sdl3.c
    game/platform/sdl3/data_folder.c
    game/platform/sdl3/platform_user_tree_sdl3.c
    game/platform/sdl3/platform_drop_sdl3.c
    game/platform/sdl3/platform_dialog_sdl3.c
    game/platform/sdl3/platform_present_sdl3.c
    game/platform/sdl3/platform_pool_sdl3.c
    game/platform/sdl3/platform_priority_sdl3.c
    game/platform/priority_policy.c
    game/platform/window_fit.c
    game/platform/os_info.c
    game/platform/fullscreen_key.c
    game/platform/vsync_plan.c
    game/platform/frame_stats.c)   # platform_sdl3.c split by responsibility; the tests that link the platform list them all
add_executable(tnfs
    game/main.c
    launcher/setup_cd.c
    launcher/cd_install.c
    game/frontend/config.c
    game/frontend/ea_lib.c
    game/frontend/lunar_art_bank.c
    game/frontend/added_best_art_bank.c
    game/frontend/frontend.c
    game/frontend/menu_glue.c
    game/frontend/menu_glue_dialogs.c
    game/frontend/menu_glue_extras.c
    game/frontend/menu_glue_network.c
    game/frontend/menu_glue_screens.c
    game/frontend/menu_glue_setup.c
    game/frontend/link_game.c
    game/frontend/link_messages.c
    game/frontend/link_session.c
    game/frontend/link_central.c
    game/frontend/link_mode_glue.c
    game/frontend/link_race.c
    game/frontend/link_rules.c
    game/frontend/central_glue.c
    game/frontend/central_glue_net_setup.c
    game/frontend/central_glue_choice.c
    game/frontend/car_card_marks.c
    game/frontend/card_overlay_glue.c
    game/frontend/central_glue_games.c
    game/frontend/central_glue_results.c
    game/frontend/central_glue_auto.c
    game/frontend/central_glue_cups.c
    game/frontend/central_glue_race.c
    game/frontend/central_glue_options.c
    game/frontend/central_glue_setup.c
    game/frontend/central_glue_tracks.c
    game/frontend/central_glue_plus.c
    game/frontend/central_pages.c
    game/frontend/central_options_text.c
    game/frontend/own_row_text.c
    game/frontend/menu_audio.c
    game/frontend/screens.c
    game/sys/input.c
    game/sys/bands.c
    game/sys/band_index.c
    game/sys/pointer.c
    game/sys/log_header.c
    game/sys/text.c
    game/sys/text_label.c
    game/sys/timer.c
    game/sys/video.c
    game/viewer/asset_viewer.c
    game/viewer/drive_palette.c
    game/viewer/drive_smoke.c
    game/viewer/drive_autopilot.c
    game/viewer/drive_input.c
    game/viewer/drive_interp.c
    game/viewer/light_edit.c
    game/viewer/race_stats.c
    game/viewer/race_stats_draw.c
    game/viewer/pedals_hud.c
    game/viewer/wrong_way_draw.c
    game/viewer/draw_rands.c
    game/viewer/drive_slide.c
    game/viewer/layer_compose.c
    game/viewer/drive_joy.c
    game/viewer/drive_keys.c
    game/viewer/drive_ghost.c
    game/viewer/drive_replay.c
    game/viewer/drive_tv.c
    game/viewer/drive_panel.c
    game/viewer/drive_pause.c
    game/viewer/drive_menu.c
    game/viewer/drive_chat.c
    game/viewer/drive_hud.c game/viewer/drive_hud_load.c game/viewer/drive_hud_police.c
    game/viewer/drive_hud_mask.c
    game/viewer/drive_audio.c game/viewer/drive_audio_dump.c game/viewer/drive_audio_music.c
    game/viewer/engine_audition.c
    game/viewer/drive_mirror.c
    game/viewer/modern_road.c
    game/viewer/cone_cells.c
    game/viewer/tunnel_cells.c
    game/viewer/tunnel_cells_draw.c
    game/viewer/mouth_cells.c
    game/viewer/modern_look.c
    game/viewer/weather_draw.c
    game/viewer/wiper_art.c
    game/viewer/wiper_draw.c
    game/viewer/wiper_scene.c
    game/viewer/spray_v4_draw.c
    game/viewer/spray_v4_art.c
    game/race/spray_v4.c
    game/race/vapour_car.c
    game/race/sparks.c
    game/race/sparks_race.c
    game/viewer/sparks_draw.c
    game/viewer/roadblock_draw.c
    game/viewer/view_roadblock.c
    game/viewer/helicopter_draw.c
    game/viewer/view_helicopter.c
    game/viewer/view_police_radio.c
    game/viewer/horizon_smooth.c
    game/viewer/sky_art_draw.c
    game/viewer/sky_smooth.c
    game/viewer/drive_bumper.c
    game/viewer/model_view.c
    game/viewer/object_sink.c
    game/viewer/body_shine.c
    game/viewer/shade_shown.c
    game/viewer/soft_shadow.c
    game/viewer/ported_view.c
    game/viewer/view_lamps.c
    game/viewer/view_pick.c
    game/viewer/view_screen.c
    game/viewer/view_sparks.c
    game/viewer/view_spray.c
    game/viewer/view_rain.c
    game/viewer/view_cars.c
    game/viewer/view_tags.c
    game/viewer/view_sky.c
    game/viewer/gen_sky.c
    game/viewer/gen_sky_mood.c
    game/viewer/sky_tilt.c
    game/viewer/sun_flare.c
    game/viewer/gen_sky_race.c
    game/viewer/view_frame.c
    game/viewer/view_smoke.c
    game/viewer/view_models.c
    game/viewer/view_light_tables.c
    game/viewer/view_light.c
    game/viewer/view_tables.c
    game/viewer/view_weather.c
    game/viewer/follow_arm.c
    game/viewer/follow_behind.c
    game/viewer/ported_viewport.c
    game/viewer/raster.c
    game/viewer/track_load.c
    game/viewer/track_sky.c
    game/viewer/ppm_write.c
    game/viewer/scenery_dump.c
    game/viewer/track_fly.c
    game/viewer/drive_wide.c game/viewer/drive_wide_classes.c
    game/viewer/drive_wide_dump.c
    game/viewer/drive_wide_pointer.c
    game/viewer/drive_wide_wipers.c
    game/viewer/drive_wide_dash.c
    game/viewer/dash_wide.c
    game/viewer/drive_draw.c
    game/viewer/drive_bumper_draw.c
    game/viewer/door_mirror.c
    game/viewer/drive_run.c game/viewer/drive_run_image.c
    game/viewer/drive_run_shot.c game/viewer/drive_run_sound.c game/viewer/drive_run_start.c game/viewer/live_run.c
    game/viewer/track_viewer.c game/viewer/track_viewer_replay.c
    game/viewer/track_viewer_field.c
    game/viewer/track_viewer_wet.c
    game/viewer/replay_mode.c
    game/viewer/track_viewer_cars.c
    game/viewer/viewer_main.c
    ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c
    game/platform/sdl3/first_run_sdl3.c
    game/platform/sdl3/manager_open_sdl3.c
    game/platform/sdl3/platform_joy_sdl3.c game/platform/sdl3/platform_joy_forces_sdl3.c
    game/platform/sdl3/update_sdl3.c game/platform/sdl3/stats_sender.c
    game/platform/sdl3/process_pipe.c
    game/platform/joy_slots.c
    game/frontend/fullscreen_toggle.c
    game/platform/sdl3/win_console.c
)
if(NOT TNFS_RELEASE)
    target_compile_definitions(tnfs PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")   # main.c: a development build run from the repository takes ./original when there is no --data
else()
    target_compile_definitions(tnfs PRIVATE TNFS_RELEASE_BUILD=1)   # update_sdl3.c: only a release build asks our API or sends it an event
endif()
target_link_libraries(tnfs PRIVATE tnfs_game)
if(WIN32)   # the program's icon (Explorer, the taskbar) and its name (Task Manager, the file's properties): data/icon/spirited.ico and the version block as a resource. The project's languages are C only: without RC the .rc is not compiled and the exe has the system's default icon.
    enable_language(RC)
    set(TNFS_ICON_ICO "${CMAKE_SOURCE_DIR}/data/icon/spirited.ico")
    set(TNFS_UTF8_MANIFEST "${CMAKE_SOURCE_DIR}/game/sys/utf8.manifest")
    configure_file(game/sys/spirited.rc.in "${CMAKE_BINARY_DIR}/generated/spirited.rc" @ONLY)
    target_sources(tnfs PRIVATE "${CMAKE_BINARY_DIR}/generated/spirited.rc")
    if(TNFS_RELEASE)   # the release is a GUI program: no console window beside the game (win_console.c gives a terminal its output, --console opens one); the development and CI builds stay console programs, their tests read the output
        set_target_properties(tnfs PROPERTIES WIN32_EXECUTABLE TRUE)
    endif()
endif()
if(UNIX AND NOT APPLE)
    target_link_libraries(tnfs PRIVATE m)
endif()
target_compile_options(tnfs PRIVATE ${TNFS_WARNINGS})

if(EMSCRIPTEN)
    set(CMAKE_EXECUTABLE_SUFFIX ".html")
    target_compile_options(tnfs PRIVATE --use-port=sdl3)
    target_link_options(tnfs PRIVATE --use-port=sdl3 -sASYNCIFY -sALLOW_MEMORY_GROWTH)
else()
    find_package(SDL3 REQUIRED CONFIG)
    target_link_libraries(tnfs PRIVATE SDL3::SDL3)
endif()

# The drafts of the hand-made car masks (tools/car_mask_draft.c): reads the CD's CARFAMS, writes PNGs.
if(NOT EMSCRIPTEN)
    add_executable(car_mask_draft tools/car_mask_draft.c game/viewer/drive_livery.c)
    target_link_libraries(car_mask_draft PRIVATE tnfs_game)
    target_compile_options(car_mask_draft PRIVATE ${TNFS_WARNINGS})
endif()

# The textures a track's reflective mask is painted over (tools/track_mask_draft.c): reads the CD's ETRACKFM, writes PNGs.
if(NOT EMSCRIPTEN)
    add_executable(track_mask_draft tools/track_mask_draft.c)
    target_link_libraries(track_mask_draft PRIVATE tnfs_game)
    target_compile_options(track_mask_draft PRIVATE ${TNFS_WARNINGS})
endif()

# The first yellow layer of the track masks from the built-in lamp table (tools/track_lamp_marks.c): reads the CD's ETRACKFM, writes the slot masks' PNGs.
if(NOT EMSCRIPTEN)
    add_executable(track_lamp_marks tools/track_lamp_marks.c)
    target_link_libraries(track_lamp_marks PRIVATE tnfs_game)
    target_compile_options(track_lamp_marks PRIVATE ${TNFS_WARNINGS})
endif()

# The studio command line: file formats only, no game code and no SDL.
if(NOT EMSCRIPTEN)
    # tnfs_tools: what the command line and the car editor share (dep59 1b): every studio command but the argument parsing of main.c
    if(WIN32)   # the card's pictures from a game child process are POSIX spawn: Windows has the stub
        set(TNFS_CARD_SHOT studio/car_card_shot_win.c)
    else()
        set(TNFS_CARD_SHOT studio/car_card_shot.c)
    endif()
    add_library(tnfs_tools STATIC studio/fsio.c studio/slot.c studio/track_new.c studio/help.c studio/car_new.c studio/car_import.c studio/car_resize.c studio/car_texture.c studio/car_wheel.c studio/car_kit.c studio/car_skins.c studio/car_kit_migrate.c studio/wide_dash_kit.c studio/track_kit.c studio/track_kit_object.c studio/car_kit_check.c studio/car_view.c studio/car_card.c ${TNFS_CARD_SHOT} studio/car_masks.c studio/mod_validate.c studio/mod_pack.c studio/fam_command.c studio/pack_tree.c studio/gt2.c studio/nfs3.c studio/nfs3_track.c studio/hs_track.c studio/track_project.c studio/nfs2.c studio/nfs2_track.c studio/nfs2_dress.c studio/nfs2_dress_paint.c studio/nfs2_dress_sky.c studio/od1.c studio/disc_import.c studio/dash_piece.c studio/dash_new.c studio/dash_psd.c)
    target_include_directories(tnfs_tools PUBLIC .)
    target_link_libraries(tnfs_tools PUBLIC tnfs_core)
    target_compile_options(tnfs_tools PRIVATE ${TNFS_WARNINGS})
    add_executable(tnfs-studio studio/main.c)
    add_executable(model_build_piece tests/model_build_piece.c)
    target_link_libraries(model_build_piece PRIVATE tnfs_core)
    target_compile_options(model_build_piece PRIVATE ${TNFS_WARNINGS})
    add_executable(blender_like_tool tests/blender_like_tool.c)   # dep71: Blender's OBJ exporter as the tests know it
    target_compile_options(blender_like_tool PRIVATE ${TNFS_WARNINGS})
    target_include_directories(tnfs-studio PRIVATE .)
    target_link_libraries(tnfs-studio PRIVATE tnfs_tools tnfs_core)
    target_compile_options(tnfs-studio PRIVATE ${TNFS_WARNINGS})
    add_executable(test_car_masks tests/test_car_masks.c)   # tnfs-studio car masks, on a synthetic kit
    target_include_directories(test_car_masks PRIVATE tests)
    target_link_libraries(test_car_masks PRIVATE tnfs_tools tnfs_core)
    target_compile_options(test_car_masks PRIVATE ${TNFS_WARNINGS})
    add_test(NAME car_masks COMMAND test_car_masks)
    add_executable(test_fsio tests/test_fsio.c)   # the studio's file layer: a file written over one that is there
    target_include_directories(test_fsio PRIVATE tests)
    target_link_libraries(test_fsio PRIVATE tnfs_tools tnfs_core)
    target_compile_options(test_fsio PRIVATE ${TNFS_WARNINGS})
    add_test(NAME fsio COMMAND test_fsio)
    # the catalogue's index.txt from a folder of zips (docs/modding/catalogue.md), run by whoever publishes; not shipped
    add_executable(catalogue_index tools/catalogue_index.c)
    target_link_libraries(catalogue_index PRIVATE tnfs_tools tnfs_core)
    target_compile_options(catalogue_index PRIVATE ${TNFS_WARNINGS})
    add_test(NAME catalogue_index_tool COMMAND sh ${CMAKE_SOURCE_DIR}/tests/catalogue_index_tool.sh $<TARGET_FILE:catalogue_index> ${CMAKE_COMMAND} $<TARGET_FILE:tnfs-studio>)
    find_package(Python3 COMPONENTS Interpreter)
    if(Python3_FOUND AND NOT WIN32)   # tools/catalogue_collect.py: the next index from a Studio workspace
        add_test(NAME catalogue_collect COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tests/catalogue_collect.py $<TARGET_FILE:tnfs> $<TARGET_FILE:catalogue_index>)
    endif()
    # dep100 item 6: the originals as kits (editor/car_export_kit.c), run by tools/migrate_originals.py; not shipped
    add_executable(car_export_kits tools/car_export_kits.c tools/car_migrate_art.c editor/car_export_kit.c editor/car_export.c)
    target_include_directories(car_export_kits PRIVATE editor ${CMAKE_SOURCE_DIR})
    target_link_libraries(car_export_kits PRIVATE tnfs_tools tnfs_core)
    target_compile_options(car_export_kits PRIVATE ${TNFS_WARNINGS})
endif()

option(TNFS_EDITOR "Build the track editor (tnfs-track-editor, Dear ImGui)" ON)
option(TNFS_LAUNCHER "Build Spirited Drive Manager (tnfs-launcher, Dear ImGui)" ${TNFS_EDITOR})
if(NOT EMSCRIPTEN AND (TNFS_EDITOR OR TNFS_LAUNCHER))
    # The programs beside the game that have a Dear ImGui interface (third_party/imgui, docking branch, MIT): compiled as C++ without our warnings, it is not our code.
    enable_language(CXX)
    if(CMAKE_C_FLAGS MATCHES "-fsanitize")   # the sanitizer job sets the C flags only: the C++ objects and the link must carry them too
        string(APPEND CMAKE_CXX_FLAGS " ${CMAKE_C_FLAGS}")
    endif()
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    find_package(SDL3 REQUIRED CONFIG)
    add_library(imgui STATIC
        third_party/imgui/imgui.cpp third_party/imgui/imgui_draw.cpp third_party/imgui/imgui_tables.cpp third_party/imgui/imgui_widgets.cpp
        third_party/imgui/imgui_impl_sdl3.cpp third_party/imgui/imgui_impl_sdlrenderer3.cpp)
    target_include_directories(imgui PUBLIC third_party/imgui)
    target_link_libraries(imgui PUBLIC SDL3::SDL3)
    if(MSVC)
        target_compile_options(imgui PRIVATE /w)
    else()
        target_compile_options(imgui PRIVATE -w)
    endif()
    # the style and the widgets Studio and the Manager share (ui_kit/): they look alike
    add_library(tnfs_ui_kit STATIC ui_kit/ui_theme.cpp ui_kit/ui_probe.cpp ui_kit/help_marker.cpp ui_kit/table_fit.cpp ui_kit/text_elided.cpp ui_kit/path_elide.c)
    target_include_directories(tnfs_ui_kit PUBLIC ui_kit)
    target_link_libraries(tnfs_ui_kit PUBLIC imgui)
    target_compile_options(tnfs_ui_kit PRIVATE ${TNFS_WARNINGS})
    add_executable(test_ui_theme tests/test_ui_theme.cpp)   # the Manager's colours are the game's reds
    target_link_libraries(test_ui_theme PRIVATE tnfs_ui_kit)
    target_compile_options(test_ui_theme PRIVATE ${TNFS_WARNINGS})
    add_test(NAME ui_theme COMMAND test_ui_theme)
    if(NOT MSVC)
        target_compile_options(tnfs_ui_kit PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti>)
    endif()
endif()
if(NOT EMSCRIPTEN AND (TNFS_LAUNCHER OR TNFS_EDITOR))
    # the two faces of the Manager and Studio (SIL OFL, launcher/fonts/) as bytes in the program, like the icon: nothing to find at run time
    foreach(font CopperplateCC-Bold AtkinsonHyperlegible-Regular)
        file(READ "${CMAKE_SOURCE_DIR}/launcher/fonts/${font}.ttf" TNFS_FONT_HEX HEX)
        string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," TNFS_FONT_BYTES "${TNFS_FONT_HEX}")
        file(WRITE "${CMAKE_BINARY_DIR}/generated/font_${font}.inc" "${TNFS_FONT_BYTES}\n")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/launcher/fonts/${font}.ttf")
    endforeach()
endif()
if(NOT EMSCRIPTEN AND TNFS_LAUNCHER)
    # Spirited Drive Manager (notes/studio-m5-plan): the optional program that manages editions and mods; the game opens as ever
    # the editions are the game's own files: its code reads and writes them (game/sys), with its user folder (the platform sources)
    set(TNFS_LAUNCHER_SOURCES launcher/main.c launcher/main_data.c game/platform/sdl3/data_move.c launcher/play.c launcher/installed.c launcher/setup.c launcher/data_choice.c launcher/detail.c launcher/manager_window.cpp launcher/manager_fonts.cpp launcher/manager_gauge.cpp launcher/manager_setup_page.cpp launcher/manager_draw.cpp launcher/highlight_sound.c launcher/manager_ui.cpp launcher/manager_play_page.cpp launcher/editions_model.c launcher/tournaments_model.c launcher/export_popup.cpp
        launcher/editions_page.cpp launcher/tournaments_page.cpp launcher/catalogue_get.c launcher/catalogue_model.c launcher/catalogue_run.c launcher/catalogue_page.cpp launcher/cd_install.c launcher/setup_copy.c
        editor/game_find.c editor/capture.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c
        game/platform/sdl3/update_sdl3.c game/platform/sdl3/stats_sender.c game/platform/sdl3/process_pipe.c game/platform/sdl3/platform_joy_sdl3.c game/platform/sdl3/platform_joy_forces_sdl3.c game/platform/joy_slots.c game/sys/port_old_files.c)
    # the Manager, and the same with the Catalogue page against the test's own server (tests/manager_catalogue.py; never packaged)
    set(TNFS_LAUNCHERS tnfs-launcher)
    # and the same with every page, for the tests of the pages the shipped one hides (never packaged)
    if(NOT WIN32)
        list(APPEND TNFS_LAUNCHERS tnfs-launcher-catalogue tnfs-launcher-content)
    endif()
    # Editions and Mods are hidden until they ship (their code stays)
    option(TNFS_CONTENT_PAGES "The Manager's Editions, Tournaments and Mods pages" OFF)
    # the Catalogue page stays off until the catalogue is published (its keys are not yet in the program)
    option(TNFS_CATALOGUE "The Manager's Catalogue page" OFF)
    # the Manager's fixed art (tools/manager_art.py): the dashboard relief with the header band
    file(READ "${CMAKE_SOURCE_DIR}/launcher/art/background.png" TNFS_BACKGROUND_HEX HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," TNFS_BACKGROUND_BYTES "${TNFS_BACKGROUND_HEX}")
    file(WRITE "${CMAKE_BINARY_DIR}/generated/manager_background.inc" "${TNFS_BACKGROUND_BYTES}\n")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/launcher/art/background.png")
    # behind Setup's progress (the same tool): the rev counter between two dials
    file(READ "${CMAKE_SOURCE_DIR}/launcher/art/dashboard.png" TNFS_DASHBOARD_HEX HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," TNFS_DASHBOARD_BYTES "${TNFS_DASHBOARD_HEX}")
    file(WRITE "${CMAKE_BINARY_DIR}/generated/manager_dashboard.inc" "${TNFS_DASHBOARD_BYTES}\n")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/launcher/art/dashboard.png")
    # the pictures of the game's own tournaments (data/tournament_cards), for the Tournaments page to show
    foreach(card circuit-masters midnight-cup dust-devil-rally)
        file(READ "${CMAKE_SOURCE_DIR}/data/tournament_cards/${card}.png" TNFS_CARD_HEX HEX)
        string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," TNFS_CARD_BYTES "${TNFS_CARD_HEX}")
        file(WRITE "${CMAKE_BINARY_DIR}/generated/card_${card}.inc" "${TNFS_CARD_BYTES}\n")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/data/tournament_cards/${card}.png")
    endforeach()
    foreach(launcher ${TNFS_LAUNCHERS})
        add_executable(${launcher} ${TNFS_LAUNCHER_SOURCES})
        target_include_directories(${launcher} PRIVATE "${CMAKE_BINARY_DIR}/generated")
        target_include_directories(${launcher} PRIVATE launcher editor ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/game ${CMAKE_SOURCE_DIR}/game/sys)
        target_link_libraries(${launcher} PRIVATE tnfs_game SDL3::SDL3 tnfs_ui_kit imgui)
        if(UNIX AND NOT APPLE)
            target_link_libraries(${launcher} PRIVATE m)
        endif()
        target_compile_options(${launcher} PRIVATE ${TNFS_WARNINGS})
        target_compile_definitions(${launcher} PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")   # installed.c: a development build takes ./original as the CD, as the game does
        if(TNFS_RELEASE)
            target_compile_definitions(${launcher} PRIVATE TNFS_RELEASE_BUILD=1)   # update_sdl3.c: Setup's first start is counted as the game's is
        endif()
        if(NOT MSVC)
            target_compile_options(${launcher} PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti>)
        endif()
    endforeach()
    if(TNFS_CONTENT_PAGES)
        target_compile_definitions(tnfs-launcher PRIVATE TNFS_CONTENT_PAGES=1)
        # and the game installs and reads Edition and tournament mods (game/sys/edition_file.h)
        target_compile_definitions(tnfs_game_logic PUBLIC TNFS_EDITION_MODS=1)
    endif()
    if(TNFS_CATALOGUE)
        target_compile_definitions(tnfs-launcher PRIVATE TNFS_CATALOGUE_PAGE=1)
    endif()
    if(TARGET tnfs-launcher-content)
        target_compile_definitions(tnfs-launcher-content PRIVATE TNFS_CONTENT_PAGES=1 TNFS_EDITION_MODS=1)
    endif()
    if(TARGET tnfs-launcher-catalogue)
        target_compile_definitions(tnfs-launcher-catalogue PRIVATE TNFS_CATALOGUE_PAGE=1 TNFS_CATALOGUE_TEST=1 TNFS_CONTENT_PAGES=1 TNFS_EDITION_MODS=1)
    endif()
    if(WIN32)   # its own icon and name, and the UTF-8 paths, as the game's (game/sys/spirited.rc.in); RC and the manifest's path are set there
        set(TNFS_MANAGER_ICO "${CMAKE_SOURCE_DIR}/launcher/icon/manager.ico")
        configure_file(launcher/manager.rc.in "${CMAKE_BINARY_DIR}/generated/manager.rc" @ONLY)
        target_sources(tnfs-launcher PRIVATE "${CMAKE_BINARY_DIR}/generated/manager.rc")
        if(TNFS_RELEASE)
            set_target_properties(tnfs-launcher PROPERTIES WIN32_EXECUTABLE TRUE)
        endif()
    endif()
endif()
if(NOT EMSCRIPTEN AND TNFS_EDITOR)
    # The track editor (notes/dep59-track-editor-design.md, phase 1a): its own program over the core and SDL, never the game's code.
    find_package(Threads REQUIRED)   # the car build runs in its own thread (car_build_job.c), so the window is not held
    # The editor's sources that its program and several of its tests build: compiled once, linked by each (a static library gives a test only the objects it calls)
    add_library(tnfs_editor_core STATIC
        editor/app.c editor/app_car_job.c editor/app_car_model.c editor/app_game.c editor/app_save.c editor/app_race.c editor/app_ab.c editor/app_build_job.c editor/app_card_watch.c editor/app_kit_textures.c editor/app_kit_track_psd.c editor/app_dash.c editor/app_dash_drive.c editor/app_drive.c editor/app_live.c editor/app_light.c editor/app_light_run.c editor/app_mask.c editor/app_original.c
        editor/app_engine.c editor/app_wide_dash.c editor/app_dash_own.c editor/colour_edit.cpp editor/dash_own_ui.cpp editor/wide_wipers_ui.cpp editor/app_photos.c editor/app_psd.c editor/app_road_edit.c editor/app_select.c editor/app_sides.c editor/app_scenery.c editor/scenery_ops.c editor/app_slope.c editor/app_kit_art.c editor/app_track_kit.c editor/app_workspace.c editor/app_zip.c editor/arc_block.c
        editor/app_job.c editor/build.c editor/car_build_job.c editor/car_edit.c editor/car_export.c editor/car_export_kit.c editor/car_model_import.c editor/car_new_kit.c editor/track_kit_project.c editor/car_photos.c
        editor/car_handling.c editor/car_physics_from.c editor/car_base_diff.c editor/car_preview.c editor/preview_warm.c editor/car_project.c editor/car_race.c editor/car_race_command.c editor/car_race_job.c editor/car_race_user.c editor/car_table_rewrite.c editor/card_backdrop.c
        editor/card_central.c editor/card_photo.c editor/catalogue_submit.c editor/colour_row_diff.c editor/drive_session.c editor/drive_state.c editor/duplicate.c editor/app_clone.c editor/app_create.c editor/app_drive_settings.c editor/aw6_scan.c editor/aw6_manifest.c editor/aw6_import.c editor/aw6_list.c editor/disc_list.c
        editor/edit_seq.c editor/game_find.c editor/idle.c editor/install_job.c editor/key_ops.c editor/project_art.c editor/kit_art.c editor/kit_art_add.c editor/kit_track_psd.c editor/kit_plan.c editor/kit_points.c editor/kit_reshape.c editor/kit_road.c editor/kit_scenery.c editor/kit_sky.c editor/kit_unsaved.c editor/library.c editor/library_job.c editor/library_picture.c editor/light_compare.c editor/project_files.c
        editor/light_band.c editor/light_brush.c editor/light_clip.c editor/light_drive.c editor/light_engine_file.c editor/light_photo.c editor/light_pools.c editor/live_client.c editor/live_orbit.c editor/live_view.c editor/light_rows.c editor/light_strip.c editor/light_track.c editor/light_track_write.c editor/light_track_copy.c editor/light_track_session.c
        editor/mask_changes.c editor/mask_edit.c editor/mask_tex.c editor/model_scene.c editor/model_view.c editor/night_view.c editor/original_track.c
        editor/original_track_trace.c editor/path_expand.c editor/pipes_view.c editor/point_ops.c editor/police_cars.c editor/proc_run.c editor/project_trace.c editor/project.c editor/provenance.c editor/format2.c
        editor/psd_convert.c editor/psd_job.c editor/psd_stale.c editor/race_colours.c editor/race_sheet.c editor/selection.c editor/session.c
        editor/shortcut_keys.c editor/slope_block.c editor/sources.c editor/status_log.c editor/studio_log.c editor/texture_file.c editor/track_help.c
        editor/track_mask_make_psd.c editor/track_masks.c editor/track_tex.c editor/track_undo.c editor/trash.c editor/tweak.c editor/tweak_skip.c editor/value_help.c
        editor/view.c editor/window_fit.c editor/wizard.c editor/workspace.c game/sys/data_check.c game/sys/data_manifest.c game/sys/exe_builds.c game/sys/port_log.c game/sys/log_path.c
       )
    target_include_directories(tnfs_editor_core PRIVATE editor ${CMAKE_SOURCE_DIR})
    target_compile_definitions(tnfs_editor_core PUBLIC TNFS_RENAME_REPLACES)   # core/win_posix.h; its tests and Studio get it too
    target_link_libraries(tnfs_editor_core PUBLIC tnfs_tools tnfs_ui_kit Threads::Threads)   # tnfs_core comes with tnfs_tools
    target_link_libraries(tnfs_editor_core PRIVATE tnfs_game_logic)   # the game's lamp textures (light_pools.c)
    target_compile_options(tnfs_editor_core PRIVATE ${TNFS_WARNINGS})
    add_executable(tnfs-track-editor editor/app_new_car.c editor/wizard_popup.cpp editor/import_popup.cpp editor/import_nfs_tracks.cpp editor/nfs_import.c editor/app_physics.c editor/physics_popup.cpp editor/handling_panel.cpp editor/main.c editor/main_dialog.c editor/main_game.c editor/main_args.c editor/perf.c editor/status_bar.cpp editor/project_bar.cpp editor/step_nav.cpp editor/log_panel.cpp editor/steps.c editor/steps_at_once.c editor/edit_clipboard.cpp editor/race_look_ui.cpp editor/drive_panel.cpp editor/live_view_panel.cpp editor/zip_dialog.cpp editor/strip_panel.cpp editor/light_panel.cpp editor/light_band_panel.cpp editor/light_compare_panel.cpp editor/light_track_panel.cpp editor/light_lines_panel.cpp editor/light_rows_panel.cpp editor/light_shade_panel.cpp editor/light_strip_bar.cpp editor/library_thumbs.cpp editor/photo_thumbs.cpp editor/library_window.cpp editor/command_keys.cpp editor/art.c editor/capture.c editor/interact.c editor/app_sheet.c editor/ui.cpp editor/ui_panels.cpp editor/dock_layouts.cpp editor/main_menu.cpp editor/track_shortcuts.cpp editor/viewport.cpp editor/panels.cpp editor/gameplay_panel.cpp editor/road_key_panel.cpp editor/car_panels.cpp editor/car_masks_panel.cpp editor/mask_panel.cpp editor/changes_panel.cpp editor/files_panel.cpp editor/preview_panel.cpp editor/photo_view.cpp editor/model_panel.cpp editor/pipes_panel.cpp editor/popup_panel.cpp editor/radar_panel.cpp editor/model_toolbar.cpp editor/app_colour.c editor/app_points.c editor/slope_panel.cpp editor/curve_panel.cpp editor/sheet_ui.cpp editor/app_export_track.c editor/kit_panel.cpp editor/kit_layout_panel.cpp editor/kit_road_rows.cpp editor/kit_plan_view.cpp editor/kit_scenery_panel.cpp editor/kit_art_panel.cpp editor/kit_sky_panel.cpp editor/app_track_masks.c editor/app_car_copy.c editor/track_masks_panel.cpp editor/app_tweak.c editor/app_catalogue.c launcher/catalogue_get.c editor/catalogue_panel.cpp editor/sound_listen.c editor/scenery_panel.cpp editor/tweak_pack.c editor/tweak_panel.cpp editor/settings_popup.cpp game/platform/sdl3/data_folder.c)
    target_sources(tnfs-track-editor PRIVATE editor/ui_textures.cpp launcher/manager_fonts.cpp ${CMAKE_BINARY_DIR}/generated/tnfs_version.c)
    set_source_files_properties(editor/main.c PROPERTIES COMPILE_DEFINITIONS STUDIO_GIT_HASH="${TNFS_GIT_HASH}")   # for Studio's log
    target_include_directories(tnfs-track-editor PRIVATE ${CMAKE_SOURCE_DIR} launcher "${CMAKE_BINARY_DIR}/generated")
    target_link_libraries(tnfs-track-editor PRIVATE tnfs_editor_core tnfs_ui_kit SDL3::SDL3 imgui Threads::Threads)
    if(WIN32)   # UTF-8 paths and arguments, as the game has them (game/sys/utf8.manifest)
        configure_file(editor/studio_win.rc.in "${CMAKE_BINARY_DIR}/generated/studio.rc" @ONLY)
        target_sources(tnfs-track-editor PRIVATE "${CMAKE_BINARY_DIR}/generated/studio.rc")
    endif()
    # the generic art a new project copies (editor/art/README.md): beside the program in a build tree, in Contents/Resources in the app (tools/package_macos.sh)
    add_custom_command(TARGET tnfs-track-editor POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_SOURCE_DIR}/editor/art/GENERIC.FAM $<TARGET_FILE_DIR:tnfs-track-editor>/GENERIC.FAM)
    # New > Car's empty car, beside the program the same way
    add_custom_command(TARGET tnfs-track-editor POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/editor/art/empty_car $<TARGET_FILE_DIR:tnfs-track-editor>/empty_car)
    add_executable(test_editor_install tests/test_editor_install.c)   # the editor's install, without its window
    target_include_directories(test_editor_install PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_install PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_install PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_paths tests/test_editor_paths.c)   # saving over a file, the scratch folder, the trash: the same on every system
    target_link_libraries(test_editor_paths PRIVATE tnfs_editor_core)
    target_include_directories(test_editor_paths PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_compile_options(test_editor_paths PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_proc_run tests/test_editor_proc_run.c editor/proc_run.c)   # the programs Studio runs, alone: no DLL of the editor's on Windows
    target_include_directories(test_editor_proc_run PRIVATE editor tests)
    target_compile_options(test_editor_proc_run PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_game_find tests/test_editor_game_find.c)   # where Studio looks for the game, on any layout
    target_link_libraries(test_editor_game_find PRIVATE tnfs_editor_core)
    target_include_directories(test_editor_game_find PRIVATE editor tests)
    target_compile_options(test_editor_game_find PRIVATE ${TNFS_WARNINGS})
    add_executable(test_generic_art_shades tests/test_generic_art_shades.c)   # the bundled generic art keeps its lines' hue under a shadow
    target_link_libraries(test_generic_art_shades PRIVATE tnfs_core)
    target_compile_options(test_generic_art_shades PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_verge tests/test_editor_verge.c)   # a track project's verge material: edge= read, written, and in the build's card
    target_include_directories(test_editor_verge PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_verge PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_verge PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_track_help tests/test_editor_track_help.c)   # the one help of the track editor's interface: mouse and keys
    target_include_directories(test_editor_track_help PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_track_help PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_track_help PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_value_help tests/test_editor_value_help.c)   # every road value's row says what it is for (our feedback T9)
    target_include_directories(test_editor_value_help PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_value_help PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_value_help PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_path_elide tests/test_editor_path_elide.c)   # a long path in one line, "..." in its middle
    target_link_libraries(test_editor_path_elide PRIVATE tnfs_editor_core)
    target_include_directories(test_editor_path_elide PRIVATE editor tests)
    target_compile_options(test_editor_path_elide PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_status_log tests/test_editor_status_log.c)   # the status bar's messages and the naming of a stall
    target_link_libraries(test_editor_status_log PRIVATE tnfs_editor_core)
    target_include_directories(test_editor_status_log PRIVATE editor tests)
    target_compile_options(test_editor_status_log PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_idle tests/test_editor_idle.c)   # the window at rest is drawn every half second, not every frame
    target_link_libraries(test_editor_idle PRIVATE tnfs_editor_core)
    target_include_directories(test_editor_idle PRIVATE editor tests ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/core ${CMAKE_SOURCE_DIR}/game ${CMAKE_SOURCE_DIR}/game/sys)
    target_compile_options(test_editor_idle PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_selection tests/test_editor_selection.c)   # dep87: the selected control points
    target_include_directories(test_editor_selection PRIVATE editor tests)
    target_link_libraries(test_editor_selection PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_selection PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_point_ops tests/test_editor_point_ops.c)   # dep87 1b: paste, mirror, reverse a run of points
    target_include_directories(test_editor_point_ops PRIVATE editor tests)
    target_link_libraries(test_editor_point_ops PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_point_ops PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_workspace tests/test_editor_workspace.c)   # the workspace folder: cars/ and tracks/, what it lists, where a dialog starts
    target_link_libraries(test_editor_workspace PRIVATE tnfs_editor_core)
    target_include_directories(test_editor_workspace PRIVATE editor tests)
    target_compile_options(test_editor_workspace PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_aw6 tests/test_editor_aw6.c)   # the scan of an Action Ware 6 folder, on a synthetic tree
    target_include_directories(test_editor_aw6 PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_aw6 PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_aw6 PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_sources tests/test_editor_sources.c)   # Settings > Sources: the verdict on a folder (synthetic files), the kept paths
    target_include_directories(test_editor_sources PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_sources PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_sources PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_provenance tests/test_editor_provenance.c editor/provenance.c)   # each file of a mod's build: own, the CD's or patched (a CD of the test's own)
    target_include_directories(test_editor_provenance PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_provenance PRIVATE tnfs_tools tnfs_core)
    target_compile_options(test_editor_provenance PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_format2 tests/test_editor_format2.c editor/format2.c editor/provenance.c)   # a kit car's format 2 zip: no byte of the CD in it, and the installer makes its files again
    target_include_directories(test_editor_format2 PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_format2 PRIVATE tnfs_tools tnfs_core)
    target_compile_options(test_editor_format2 PRIVATE ${TNFS_WARNINGS})
    add_executable(test_track_kit_circuit tests/test_track_kit_circuit.c editor/provenance.c)
    target_include_directories(test_track_kit_circuit PRIVATE editor tests game ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_track_kit_circuit PRIVATE tnfs_tools tnfs_core tnfs_game)
    target_compile_options(test_track_kit_circuit PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_aw6_import tests/test_editor_aw6_import.c)   # the project made from an Action Ware 6 track, and its package
    target_include_directories(test_editor_aw6_import PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_aw6_import PRIVATE tnfs_editor_core tnfs_game_logic)
    target_compile_options(test_editor_aw6_import PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_library tests/test_editor_library.c)   # the Library's rows: kind, origin and state of each project of the workspace
    target_link_libraries(test_editor_library PRIVATE tnfs_editor_core)
    target_include_directories(test_editor_library PRIVATE editor tests)
    target_compile_options(test_editor_library PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_police_cars tests/test_editor_police_cars.c)   # the police cars a track can name
    target_link_libraries(test_editor_police_cars PRIVATE tnfs_editor_core)
    target_include_directories(test_editor_police_cars PRIVATE editor tests)
    target_compile_options(test_editor_police_cars PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_project_files tests/test_editor_project_files.c)   # the Files panel's list of a project's own files
    target_link_libraries(test_editor_project_files PRIVATE tnfs_editor_core)
    target_include_directories(test_editor_project_files PRIVATE editor tests)
    target_compile_options(test_editor_project_files PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_library_retouch tests/test_editor_library_retouch.c)   # the Library and a Retouch: one row for the tweak and its working copy
    target_link_libraries(test_editor_library_retouch PRIVATE tnfs_editor_core)
    target_include_directories(test_editor_library_retouch PRIVATE editor studio tests)
    target_compile_options(test_editor_library_retouch PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_trash tests/test_editor_trash.c)   # a Library Delete: into the system trash, never removed
    target_link_libraries(test_editor_trash PRIVATE tnfs_editor_core)
    target_include_directories(test_editor_trash PRIVATE editor tests)
    target_compile_options(test_editor_trash PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_kit_reshape tests/test_editor_kit_reshape.c)   # a whole track's road reshaped from the plan (run by editor_kit_reshape.sh)
    target_link_libraries(test_editor_kit_reshape PRIVATE tnfs_editor_core)
    target_include_directories(test_editor_kit_reshape PRIVATE editor tests)
    target_compile_options(test_editor_kit_reshape PRIVATE ${TNFS_WARNINGS})
    add_executable(test_kit_unsaved tests/test_kit_unsaved.c)   # a whole track's Save and Discard
    target_link_libraries(test_kit_unsaved PRIVATE tnfs_editor_core)
    target_include_directories(test_kit_unsaved PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_compile_options(test_kit_unsaved PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_track_kit tests/test_editor_track_kit.c)   # the Studio's track kit projects: detection and the new stem
    target_link_libraries(test_editor_track_kit PRIVATE tnfs_editor_core)
    target_include_directories(test_editor_track_kit PRIVATE editor tests)
    target_compile_options(test_editor_track_kit PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_project_art tests/test_editor_project_art.c)   # a from-scratch track's art unpacked in the project, and what Build takes
    target_link_libraries(test_editor_project_art PRIVATE tnfs_editor_core Threads::Threads)
    target_include_directories(test_editor_project_art PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_compile_options(test_editor_project_art PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_kit_track_psd tests/test_editor_kit_track_psd.c)   # a whole track's textures as PSDs
    target_link_libraries(test_editor_kit_track_psd PRIVATE tnfs_editor_core)
    target_include_directories(test_editor_kit_track_psd PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_compile_options(test_editor_kit_track_psd PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_kit_art tests/test_editor_kit_art.c)   # a track kit's pictures: banks, changed ones, revert (run by editor_kit_art.sh)
    target_link_libraries(test_editor_kit_art PRIVATE tnfs_editor_core)
    target_include_directories(test_editor_kit_art PRIVATE editor tests)
    target_compile_options(test_editor_kit_art PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_kit_sky tests/test_editor_kit_sky.c)   # a whole track's sky values in stage<n>/info.txt
    target_link_libraries(test_editor_kit_sky PRIVATE tnfs_editor_core tnfs_game_logic)   # the game's reader, to check what was written
    target_include_directories(test_editor_kit_sky PRIVATE editor tests)
    target_compile_options(test_editor_kit_sky PRIVATE ${TNFS_WARNINGS})
    add_test(NAME editor_kit_sky COMMAND test_editor_kit_sky ${CMAKE_BINARY_DIR}/editor_kit_sky_work)
    add_executable(test_kit_scenery tests/test_kit_scenery.c)   # a whole track's objects: the table untouched, edited in node order, its caps
    target_link_libraries(test_kit_scenery PRIVATE tnfs_editor_core)
    target_include_directories(test_kit_scenery PRIVATE editor tests)
    target_compile_options(test_kit_scenery PRIVATE ${TNFS_WARNINGS})
    add_test(NAME kit_scenery COMMAND test_kit_scenery)
    add_executable(test_editor_kit_plan tests/test_editor_kit_plan.c)   # a whole track's plan: nodes, outline and scenery equal the TRI's (run by editor_kit_plan.sh)
    target_link_libraries(test_editor_kit_plan PRIVATE tnfs_editor_core tnfs_game_logic)
    target_include_directories(test_editor_kit_plan PRIVATE editor tests game)
    target_compile_options(test_editor_kit_plan PRIVATE ${TNFS_WARNINGS})
    add_executable(test_track_kit_object tests/test_track_kit_object.c)   # a new object added to a whole track's stage (run by track_kit_object.sh)
    target_link_libraries(test_track_kit_object PRIVATE tnfs_tools tnfs_core)
    target_include_directories(test_track_kit_object PRIVATE tests)
    target_compile_options(test_track_kit_object PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_wizard tests/test_editor_wizard.c)   # the New project window's choices: which creator runs
    target_link_libraries(test_editor_wizard PRIVATE tnfs_editor_core)
    target_include_directories(test_editor_wizard PRIVATE editor tests)
    target_compile_options(test_editor_wizard PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_catalogue tests/test_editor_catalogue.c)   # Deliver > Catalogue: the form's address, the card's licence, the screenshots
    target_link_libraries(test_editor_catalogue PRIVATE tnfs_editor_core)
    target_include_directories(test_editor_catalogue PRIVATE editor tests)
    target_compile_options(test_editor_catalogue PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_original_track tests/test_editor_original_track.c)   # an original track as a workspace project: add, never overwrite, publish
    target_link_libraries(test_editor_original_track PRIVATE tnfs_editor_core)
    target_include_directories(test_editor_original_track PRIVATE editor tests)
    target_compile_options(test_editor_original_track PRIVATE ${TNFS_WARNINGS})
    add_executable(make_test_psd tests/make_test_psd.c)   # not a test: a 4 x 1 mask PSD for the shell flows
    target_include_directories(make_test_psd PRIVATE tests)
    add_executable(test_editor_track_tex tests/test_editor_track_tex.c)   # the textures of a CD track (needs the game files: registered only with original/)
    target_include_directories(test_editor_track_tex PRIVATE editor tests)
    target_link_libraries(test_editor_track_tex PRIVATE tnfs_editor_core tnfs_game)   # tnfs_core with it
    target_compile_options(test_editor_track_tex PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_track_mask_make_psd tests/test_editor_track_mask_make_psd.c)   # Create PSD: written in C, read back by the Studio's reader, never over a PSD that is there
    target_include_directories(test_editor_track_mask_make_psd PRIVATE editor tests)
    target_link_libraries(test_editor_track_mask_make_psd PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_track_mask_make_psd PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_dash_psd tests/test_editor_dash_psd.c)   # a car kit's dash.psd: the screen under a mask that starts as today's night picture
    target_include_directories(test_editor_dash_psd PRIVATE editor tests)
    target_link_libraries(test_editor_dash_psd PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_dash_psd PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_tweak_emptied_mask tests/test_editor_tweak_emptied_mask.c studio/fsio.c)   # Deliver > Game repo: a PSD emptied on purpose takes the repo's generated PNG away, a PSD that marks something leaves it
    target_include_directories(test_editor_tweak_emptied_mask PRIVATE editor tests)
    target_link_libraries(test_editor_tweak_emptied_mask PRIVATE tnfs_editor_core tnfs_game)
    target_compile_options(test_editor_tweak_emptied_mask PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_tweak_pipes tests/test_editor_tweak_pipes.c studio/fsio.c editor/tweak_pack.c)   # a car tweak's exhaust pipes: car_pipes/<STEM>.txt, listed and applied to the game repo; a track tweak's two light files
    target_include_directories(test_editor_tweak_pipes PRIVATE editor tests)
    target_link_libraries(test_editor_tweak_pipes PRIVATE tnfs_editor_core tnfs_game)
    target_compile_options(test_editor_tweak_pipes PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_track_masks tests/test_editor_track_masks.c)   # an original track's masks: PSD -> PNG, the states, never overwrite a hand-edited PNG
    target_include_directories(test_editor_track_masks PRIVATE editor tests)
    target_link_libraries(test_editor_track_masks PRIVATE tnfs_editor_core tnfs_game)   # tnfs_core with it
    target_compile_options(test_editor_track_masks PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_key_ops tests/test_editor_key_ops.c)   # dep87 1b: the profile keys of copy, paste, mirror, reverse
    target_include_directories(test_editor_key_ops PRIVATE editor tests)
    target_link_libraries(test_editor_key_ops PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_key_ops PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_key_scope tests/test_editor_key_scope.c)   # dep87 part 2: an edit changes only what is selected
    target_include_directories(test_editor_key_scope PRIVATE editor tests)
    target_link_libraries(test_editor_key_scope PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_key_scope PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_arc_block tests/test_editor_arc_block.c)   # dep88: Add curve and Add straight's points
    target_include_directories(test_editor_arc_block PRIVATE editor tests)
    target_link_libraries(test_editor_arc_block PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_arc_block PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_model_view tests/test_editor_model_view.c)   # the Model window's View choice and its Paint caption
    target_link_libraries(test_editor_model_view PRIVATE tnfs_editor_core)
    target_include_directories(test_editor_model_view PRIVATE editor tests)
    target_compile_options(test_editor_model_view PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_race_colours tests/test_editor_race_colours.c)   # «In race»: the race's screen palette and a car's colours matched to it
    target_link_libraries(test_editor_race_colours PRIVATE tnfs_editor_core)
    target_include_directories(test_editor_race_colours PRIVATE editor tests)
    target_compile_options(test_editor_race_colours PRIVATE ${TNFS_WARNINGS})
    target_compile_definitions(test_editor_race_colours PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_executable(test_colour_row_diff tests/test_colour_row_diff.c)   # Copy to game repo's line about a car's row of colors: the count, what changed, what was added or taken away
    target_link_libraries(test_colour_row_diff PRIVATE tnfs_editor_core)
    target_include_directories(test_colour_row_diff PRIVATE editor tests)
    target_compile_options(test_colour_row_diff PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_psd_stale tests/test_editor_psd_stale.c)   # Check dash: a PSD newer than the PNG made from it
    target_link_libraries(test_editor_psd_stale PRIVATE tnfs_editor_core)
    target_include_directories(test_editor_psd_stale PRIVATE editor tests)
    target_compile_options(test_editor_psd_stale PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_race_sheet tests/test_editor_race_sheet.c)   # dep98: a sheet's cells, photos, grid, labels, PNG
    target_include_directories(test_editor_race_sheet PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_race_sheet PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_race_sheet PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_window_fit tests/test_editor_window_fit.c)   # the size of Studio's window on a normal run
    target_link_libraries(test_editor_window_fit PRIVATE tnfs_editor_core)
    target_include_directories(test_editor_window_fit PRIVATE editor tests)
    target_compile_options(test_editor_window_fit PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_art_refresh tests/test_editor_art_refresh.c)   # a project's copy of the generic art, refreshed when it is an older Studio's
    target_include_directories(test_editor_art_refresh PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_art_refresh PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_art_refresh PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_texture_file tests/test_editor_texture_file.c)   # «Show texture file»: a texture's bank PNG in a car kit
    target_include_directories(test_editor_texture_file PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_texture_file PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_texture_file PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_car_project tests/test_editor_car_project.c)   # a car project: the kit's root or its coche/, what is not a car
    target_include_directories(test_editor_car_project PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_car_project PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_car_project PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_car_edit tests/test_editor_car_edit.c)   # a car's card edited: fields, colors, undo, problems, Save
    target_include_directories(test_editor_car_edit PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_car_edit PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_car_edit PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_car_export tests/test_editor_car_export.c)   # Export original car: each kind made from a fixture game folder, no game files
    target_include_directories(test_editor_car_export PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_car_export PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_car_export PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_duplicate tests/test_editor_duplicate.c)   # a Library Duplicate: the copy's own id, name and stem
    target_include_directories(test_editor_duplicate PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_duplicate PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_duplicate PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_car_new_kit tests/test_editor_car_new_kit.c)   # New car: the stem, the refusals, and with the game's files a kit made from a template
    target_include_directories(test_editor_car_new_kit PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_car_new_kit PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_car_new_kit PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_model_import tests/test_editor_model_import.c)   # Import a model: a car of another shape on a kit, and its Undo
    target_include_directories(test_editor_model_import PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_model_import PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_model_import PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_car_handling tests/test_editor_car_handling.c)   # the Handling step's values: one number of a kit's specs TSVs, and the CD cars' range
    target_include_directories(test_editor_car_handling PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_car_handling PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_car_handling PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_car_base_diff tests/test_editor_car_base_diff.c)   # Changes vs base: what a clone changed against the car it was cloned from
    target_include_directories(test_editor_car_base_diff PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_car_base_diff PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_car_base_diff PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_car_physics_from tests/test_editor_car_physics_from.c)   # Physics from: the game car's performance rows copied into a kit, the kit's own rows kept
    target_include_directories(test_editor_car_physics_from PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_car_physics_from PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_car_physics_from PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_original_track_export tests/test_editor_original_track_export.c)   # Export original track: a CD track's road as a trace and as a new track project
    target_include_directories(test_editor_original_track_export PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_original_track_export PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_original_track_export PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_drive_state tests/test_editor_drive_state.c)   # Drive's kept choice and the Tested state of a project
    target_include_directories(test_editor_drive_state PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_drive_state PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_drive_state PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_drive_session tests/test_editor_drive_session.c)   # Drive's session: the edition the scratch player folder gets and its line in restomod.cfg
    target_include_directories(test_editor_drive_session PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_drive_session PRIVATE tnfs_editor_core)
    add_executable(test_editor_car_race tests/test_editor_car_race.c)   # Test in race / Race photo: the command and environment for each kind, the job against a fake game
    target_include_directories(test_editor_car_race PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_car_race PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_car_race PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_light_photo_day tests/test_editor_light_photo_day.c)   # the photo with the real game: the Day sky
    target_include_directories(test_editor_light_photo_day PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_light_photo_day PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_light_photo_day PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_light_photo tests/test_editor_light_photo.c)   # Track light photo: the command and environment, the job against a fake game
    target_include_directories(test_editor_light_photo PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_light_photo PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_light_photo PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_pipes_view tests/test_editor_pipes_view.c)   # the exhaust pipes' markers on the Model view
    target_include_directories(test_editor_pipes_view PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_pipes_view PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_pipes_view PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_live_rail tests/test_editor_live_rail.c)   # the live view's Shift and wheel along the road
    target_include_directories(test_editor_live_rail PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_live_rail PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_live_rail PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_live_orbit tests/test_editor_live_orbit.c)   # the live view's free camera
    target_include_directories(test_editor_live_orbit PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_live_orbit PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_live_orbit PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_live_client tests/test_editor_live_client.c)   # Studio's live view client against the game itself
    target_include_directories(test_editor_live_client PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_live_client PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_live_client PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_live_conditions tests/test_editor_live_conditions.c)   # the live view's time, weather, mirror and rally in the game's picture
    target_include_directories(test_editor_live_conditions PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_live_conditions PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_live_conditions PRIVATE ${TNFS_WARNINGS})
    if(NOT WIN32)
        add_executable(test_editor_live_view tests/test_editor_live_view.c)   # the live view's session on a built project of its own
        target_include_directories(test_editor_live_view PRIVATE editor tests ${CMAKE_SOURCE_DIR})
        target_link_libraries(test_editor_live_view PRIVATE tnfs_editor_core)
        target_compile_options(test_editor_live_view PRIVATE ${TNFS_WARNINGS})
    endif()
    add_executable(test_editor_light_drive tests/test_editor_light_drive.c)   # Track light test drive: the command and environment, the job against a fake game
    target_include_directories(test_editor_light_drive PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_light_drive PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_light_drive PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_mask_edit tests/test_editor_mask_edit.c)   # the mask editor's model: pencil, fill, undo, Save, the repo's masks round trip
    target_include_directories(test_editor_mask_edit PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_mask_edit PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_mask_edit PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_car_preview tests/test_editor_car_preview.c)   # the painted preview equals the game's own paint calls
    target_include_directories(test_editor_car_preview PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_car_preview PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_car_preview PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_model_scene tests/test_editor_model_scene.c)   # the Model window's car: the Preview's texels, palette and night
    target_include_directories(test_editor_model_scene PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_model_scene PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_model_scene PRIVATE ${TNFS_WARNINGS})
    target_compile_definitions(test_editor_model_scene PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME editor_model_scene COMMAND test_editor_model_scene)
    add_executable(test_card_central tests/test_card_central.c)   # «As on the card»: Central's palette and the game's dither
    target_include_directories(test_card_central PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_card_central PRIVATE tnfs_editor_core)
    target_compile_options(test_card_central PRIVATE ${TNFS_WARNINGS})
    target_compile_definitions(test_card_central PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME card_central COMMAND test_card_central)
    add_executable(test_card_backdrop tests/test_card_backdrop.c)   # the card photo's backdrop: plain, gradient, own picture
    target_include_directories(test_card_backdrop PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_card_backdrop PRIVATE tnfs_editor_core)
    target_compile_options(test_card_backdrop PRIVATE ${TNFS_WARNINGS})
    add_test(NAME card_backdrop COMMAND test_card_backdrop)
    add_executable(test_car_photos tests/test_car_photos.c)   # the showcase photos: list, safe name, copy, sweep
    target_include_directories(test_car_photos PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_car_photos PRIVATE tnfs_editor_core)
    target_compile_options(test_car_photos PRIVATE ${TNFS_WARNINGS})
    add_test(NAME car_photos COMMAND test_car_photos)
    add_executable(test_editor_night_view tests/test_editor_night_view.c)   # the night view's switches and the state they give
    target_include_directories(test_editor_night_view PRIVATE editor tests)
    target_link_libraries(test_editor_night_view PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_night_view PRIVATE ${TNFS_WARNINGS})
    add_test(NAME editor_night_view COMMAND test_editor_night_view)
    add_executable(test_editor_path_expand tests/test_editor_path_expand.c)   # ~ and $HOME at the start of a path stand for the home folder
    target_link_libraries(test_editor_path_expand PRIVATE tnfs_editor_core)
    target_include_directories(test_editor_path_expand PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_compile_options(test_editor_path_expand PRIVATE ${TNFS_WARNINGS})
    add_test(NAME editor_path_expand COMMAND test_editor_path_expand)
    add_executable(test_editor_mask_changes tests/test_editor_mask_changes.c)   # a project's masks against the game's: unchanged, changed, new, missing
    target_include_directories(test_editor_mask_changes PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_mask_changes PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_mask_changes PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_car_table tests/test_editor_car_table.c)   # Copy to game repo's colors: a row of core/formats/car_paint.c rewritten, strictly
    target_include_directories(test_editor_car_table PRIVATE editor tests ${CMAKE_SOURCE_DIR}/core ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_car_table PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_car_table PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_psd_convert tests/test_editor_psd_convert.c)   # Convert PSD with the C reader: a folder of PSDs into the mask PNGs
    target_include_directories(test_editor_psd_convert PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_psd_convert PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_psd_convert PRIVATE ${TNFS_WARNINGS})
    add_executable(test_psd_job tests/test_psd_job.c)   # Convert PSD: the C reader runs in the background, copied into the project only when every PSD was read
    target_include_directories(test_psd_job PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_psd_job PRIVATE tnfs_editor_core Threads::Threads)
    target_compile_options(test_psd_job PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_shortcuts tests/test_editor_shortcuts.cpp editor/command_keys.cpp)   # the shortcuts' key: Cmd on a Mac, Ctrl elsewhere, in the menus and in ImGui
    target_include_directories(test_editor_shortcuts PRIVATE editor tests)
    target_link_libraries(test_editor_shortcuts PRIVATE tnfs_editor_core imgui)
    target_compile_options(test_editor_shortcuts PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_edit_clipboard tests/test_editor_edit_clipboard.cpp editor/edit_clipboard.cpp)   # Edit > Cut, Copy, Paste, Select all on the text field the user was in (a context with no window)
    target_include_directories(test_editor_edit_clipboard PRIVATE editor tests)
    target_link_libraries(test_editor_edit_clipboard PRIVATE imgui)
    target_compile_options(test_editor_edit_clipboard PRIVATE ${TNFS_WARNINGS})
    add_executable(test_stretch_colours tests/test_stretch_colours.cpp)   # Colour by's palettes: no red, orange or yellow (they read as an error or a warning)
    target_include_directories(test_stretch_colours PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_stretch_colours PRIVATE imgui tnfs_core)
    target_compile_options(test_stretch_colours PRIVATE ${TNFS_WARNINGS})
    add_executable(test_race_look_table tests/test_race_look_table.c)   # Studio's Race look against the game's Restomod table (a game test: it links the game)
    target_include_directories(test_race_look_table PRIVATE editor tests game ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_race_look_table PRIVATE tnfs_editor_core tnfs_game)
    target_compile_options(test_race_look_table PRIVATE ${TNFS_WARNINGS})
    add_test(NAME race_look_table COMMAND test_race_look_table)
    add_executable(test_editor_track_undo tests/test_editor_track_undo.c)   # a track project's undo, redo and unsaved state
    target_include_directories(test_editor_track_undo PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_track_undo PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_track_undo PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_mask_reload tests/test_editor_mask_reload.c)   # a mask changed on disk under an open car (W4)
    target_include_directories(test_editor_mask_reload PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_mask_reload PRIVATE tnfs_editor_core Threads::Threads)
    target_compile_options(test_editor_mask_reload PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_dash_own tests/test_editor_dash_own.c)   # the own dashboard's points and pictures at the App level
    target_include_directories(test_editor_dash_own PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_dash_own PRIVATE tnfs_editor_core Threads::Threads)
    target_compile_options(test_editor_dash_own PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_card_reload tests/test_editor_card_reload.c)   # the card and the car files changed on disk under an open car (W4)
    target_include_directories(test_editor_card_reload PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_card_reload PRIVATE tnfs_editor_core Threads::Threads)
    target_compile_options(test_editor_card_reload PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_kit_textures tests/test_editor_kit_textures.c)   # a kit's texture PSD saved while the car is open: the bank follows
    target_include_directories(test_editor_kit_textures PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_kit_textures PRIVATE tnfs_editor_core Threads::Threads)
    target_compile_definitions(test_editor_kit_textures PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_options(test_editor_kit_textures PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_session tests/test_editor_session.c)   # the session: recent projects, unsaved changes, open and new
    target_include_directories(test_editor_session PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_session PRIVATE tnfs_editor_core Threads::Threads)
    target_compile_options(test_editor_session PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_light_flow tests/test_editor_light_flow.c)   # the Track light window's flow at the App level: open, edit, photo of the working copy, Revert, Save, the refusals
    target_include_directories(test_editor_light_flow PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_light_flow PRIVATE tnfs_editor_core Threads::Threads)
    target_compile_options(test_editor_light_flow PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_light_compare tests/test_editor_light_compare.c)   # the Track light window's flow at the App level: open, edit, photo of the working copy, Revert, Save, the refusals
    target_include_directories(test_editor_light_compare PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_light_compare PRIVATE tnfs_editor_core Threads::Threads)
    target_compile_options(test_editor_light_compare PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_heights tests/test_editor_heights.c)   # the road keys' lanes (step 4): trace.json and the editor
    target_include_directories(test_editor_heights PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_heights PRIVATE tnfs_editor_core Threads::Threads)
    target_compile_options(test_editor_heights PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_road_picture tests/test_editor_road_picture.c)   # the road picture per stretch: trace.json version 8, the editor and the piece's strips
    target_include_directories(test_editor_road_picture PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_road_picture PRIVATE tnfs_editor_core Threads::Threads)
    target_compile_options(test_editor_road_picture PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_lanes tests/test_editor_lanes.c)   # the road keys' lanes (step 4): trace.json and the editor
    target_include_directories(test_editor_lanes PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_lanes PRIVATE tnfs_editor_core Threads::Threads)
    target_compile_options(test_editor_lanes PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_scenery tests/test_editor_scenery.c)   # the objects beside the road (M9): trace.json
    target_include_directories(test_editor_scenery PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_scenery PRIVATE tnfs_editor_core Threads::Threads)
    target_compile_options(test_editor_scenery PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_psd tests/test_editor_psd.c)   # Convert PSD through the app: refusals, a conversion, a failure
    target_include_directories(test_editor_psd PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_psd PRIVATE tnfs_editor_core Threads::Threads)
    target_compile_options(test_editor_psd PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_dash_check tests/test_editor_dash_check.c)   # Check dash through the app: the warning, Convert PSD then the cockpit photo, a failure
    target_include_directories(test_editor_dash_check PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_dash_check PRIVATE tnfs_editor_core Threads::Threads)
    target_compile_options(test_editor_dash_check PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_fence tests/test_editor_fence.c)   # the fence step: trace.json version 4 and the editor
    target_include_directories(test_editor_fence PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_fence PRIVATE tnfs_editor_core Threads::Threads)
    target_compile_options(test_editor_fence PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_view tests/test_editor_view.c)   # the top view's centring (dep95 step 7)
    target_include_directories(test_editor_view PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_view PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_view PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_slope tests/test_editor_slope.c)   # the slope tool's core (dep95 step 9)
    target_link_libraries(test_editor_slope PRIVATE tnfs_editor_core)
    target_include_directories(test_editor_slope PRIVATE editor tests)
    target_compile_options(test_editor_slope PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_light_track tests/test_editor_light_track.c)   # the Track light panel's model of the new one-file-a-track format: byte-for-byte round trip, the game's rules on every change
    target_include_directories(test_editor_light_track PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_light_track PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_light_track PRIVATE ${TNFS_WARNINGS})
    add_test(NAME editor_light_track COMMAND test_editor_light_track)
    add_executable(test_editor_light_engine tests/test_editor_light_engine.c)   # the second light engine's file, made once from the track's: the tunnels' Light and lamps by their textures' ratio
    target_include_directories(test_editor_light_engine PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_light_engine PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_light_engine PRIVATE ${TNFS_WARNINGS})
    add_test(NAME editor_light_engine COMMAND test_editor_light_engine)
    add_executable(test_editor_light_track_copy tests/test_editor_light_track_copy.c)   # Copy to... in the Track light panel: the plan and the apply of a line copied to other times
    target_include_directories(test_editor_light_track_copy PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_light_track_copy PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_light_track_copy PRIVATE ${TNFS_WARNINGS})
    add_test(NAME editor_light_track_copy COMMAND test_editor_light_track_copy)
    add_executable(test_editor_light_band tests/test_editor_light_band.c)   # the Track light window's band: the made rows with the file's rows and brightness lines, the view's zoom and pan
    target_include_directories(test_editor_light_band PRIVATE editor tests game ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_light_band PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_light_band PRIVATE ${TNFS_WARNINGS})
    add_test(NAME editor_light_band COMMAND test_editor_light_band)
    add_executable(test_editor_light_brush tests/test_editor_light_brush.c)   # the brush on the light band: strokes over its cells and the `paint` lines they write
    target_include_directories(test_editor_light_brush PRIVATE editor tests game ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_light_brush PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_light_brush PRIVATE ${TNFS_WARNINGS})
    add_test(NAME editor_light_brush COMMAND test_editor_light_brush)
    add_executable(test_editor_light_rows tests/test_editor_light_rows.c)   # the Track light window's light rows: a cell's line, Revert, the game's budget of writes, Copy to..., the game's dump
    target_include_directories(test_editor_light_rows PRIVATE editor tests game ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_light_rows PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_light_rows PRIVATE ${TNFS_WARNINGS})
    add_test(NAME editor_light_rows COMMAND test_editor_light_rows)
    add_executable(test_track_light_parity tests/test_track_light_parity.c)   # the Studio's model of a light file and the game's parser agree on the same text (the shared limits, the words, generated files); the game's test: the Studio links no game code
    target_include_directories(test_track_light_parity PRIVATE tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_track_light_parity PRIVATE tnfs_editor_core tnfs_game)   # tnfs_core with it
    target_compile_options(test_track_light_parity PRIVATE ${TNFS_WARNINGS})
    add_test(NAME track_light_parity COMMAND test_track_light_parity)
    add_executable(test_editor_light_strip tests/test_editor_light_strip.c)   # the strip of a light line (the panel's 10-strip bar): words, masks, the bar's cells
    target_include_directories(test_editor_light_strip PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_light_strip PRIVATE tnfs_editor_core)   # light_strip.c reads the point list through core/formats/light_points.c
    target_compile_options(test_editor_light_strip PRIVATE ${TNFS_WARNINGS})
    add_test(NAME editor_light_strip COMMAND test_editor_light_strip)
    add_executable(make_fake_tri tests/make_fake_tri.c)   # a synthetic TRI for the shell tests of the Track light window (the Studio reads the node count from the track's TRI)
    target_include_directories(make_fake_tri PRIVATE tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(make_fake_tri PRIVATE tnfs_core)
    target_compile_options(make_fake_tri PRIVATE ${TNFS_WARNINGS})
    add_executable(test_editor_light_track_session tests/test_editor_light_track_session.c)   # the Track light window's session on the one-file-a-track format; the TRI's node count against the old files' `nodes`
    target_include_directories(test_editor_light_track_session PRIVATE editor tests ${CMAKE_SOURCE_DIR})
    target_link_libraries(test_editor_light_track_session PRIVATE tnfs_editor_core)
    target_compile_options(test_editor_light_track_session PRIVATE ${TNFS_WARNINGS})
    if(EXISTS ${CMAKE_SOURCE_DIR}/original/SIMDATA/MISC/AL1.TRI)
        add_test(NAME editor_light_track_session COMMAND test_editor_light_track_session ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/original)
    else()
        add_test(NAME editor_light_track_session COMMAND test_editor_light_track_session ${CMAKE_SOURCE_DIR})
    endif()
    # the tools share ONLY the core with the game (our rule): the Studio and its tests never link the game's library or compile its files
    foreach(studio_target tnfs-track-editor test_editor_kit_track_psd test_editor_live_rail test_car_photos test_card_backdrop test_editor_live_conditions test_card_central test_editor_track_undo test_editor_shortcuts test_stretch_colours test_editor_edit_clipboard test_editor_car_preview test_editor_model_scene test_editor_car_export test_editor_car_new_kit test_editor_model_import test_editor_car_physics_from test_editor_car_handling test_editor_car_base_diff test_editor_original_track_export test_editor_car_race test_editor_session test_editor_psd test_editor_dash_check test_editor_light_compare test_editor_mask_reload test_editor_heights test_editor_lanes test_editor_road_picture test_editor_scenery test_editor_fence test_editor_project_art test_editor_mask_edit test_editor_light_photo test_editor_light_photo_day test_editor_live_client test_editor_light_track test_editor_light_engine test_editor_light_band test_editor_light_brush test_editor_light_rows test_editor_light_flow test_editor_card_reload test_editor_kit_textures test_editor_dash_own test_editor_mask_changes)
        get_target_property(studio_libs ${studio_target} LINK_LIBRARIES)
        get_target_property(studio_sources ${studio_target} SOURCES)
        if(studio_libs MATCHES "tnfs_game")
            message(FATAL_ERROR "${studio_target} links tnfs_game: the Studio shares only the core with the game")
        endif()
        foreach(studio_source ${studio_sources})
            if(studio_source MATCHES "^game/(viewer|race|sys|gfx|platform|frontend)/" AND NOT studio_source MATCHES "^game/sys/(data_check|data_manifest|exe_builds)[.]c$|^game/platform/sdl3/data_folder[.]c$")   # (self-contained: the check of the CD's files, core and libc only, so that Settings > Sources gives the game's own verdict; where the data folder is, SDL only, so that Studio finds the game's as the game does)
                message(FATAL_ERROR "${studio_target} compiles ${studio_source}: the Studio shares only the core with the game")
            endif()
        endforeach()
    endforeach()
    if(NOT TNFS_RELEASE)   # a packaged app holds no path of the source tree (tools/package_macos.sh checks): its Track light window asks for a folder (Choose...)
        target_compile_definitions(tnfs-track-editor PRIVATE STUDIO_LIGHT_DIR="${CMAKE_SOURCE_DIR}/data")   # the Track light window tunes the repo's light files unless --light-dir says otherwise
    endif()
    target_compile_options(tnfs-track-editor PRIVATE ${TNFS_WARNINGS})
    if(NOT MSVC)
        target_compile_options(tnfs-track-editor PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti>)
    endif()
endif()

if(NOT EMSCRIPTEN)
    enable_testing()
    if(WIN32)
        # the C library's UTF-8 paths: a program with the manifest (this test links the same .rc) makes and reads a folder named outside the ANSI code page
        add_executable(test_utf8_paths tests/test_utf8_paths.c "${CMAKE_BINARY_DIR}/generated/spirited.rc")
        target_compile_options(test_utf8_paths PRIVATE ${TNFS_WARNINGS})
        add_test(NAME utf8_paths COMMAND test_utf8_paths WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    endif()
    if(TARGET tnfs-launcher)   # Play without its window: the choice kept, the editions, the game started (the program stands in for it)
        add_executable(test_manager_play tests/test_manager_play.c launcher/play.c)
        target_include_directories(test_manager_play PRIVATE launcher tests)
        target_link_libraries(test_manager_play PRIVATE tnfs_core SDL3::SDL3)
        target_compile_options(test_manager_play PRIVATE ${TNFS_WARNINGS})
        add_test(NAME manager_play_flow COMMAND test_manager_play)
        # which machines get the Manager full screen
        add_executable(test_manager_handheld tests/test_manager_handheld.c launcher/handheld.c)
        target_include_directories(test_manager_handheld PRIVATE launcher)
        target_compile_options(test_manager_handheld PRIVATE ${TNFS_WARNINGS})
        add_test(NAME manager_handheld COMMAND test_manager_handheld)
        # the progress screen drawn by the software renderer, no window
        add_executable(test_manager_gauge tests/test_manager_gauge.cpp launcher/manager_gauge.cpp launcher/manager_fonts.cpp launcher/highlight_sound.c core/formats/bnk.c)
        target_include_directories(test_manager_gauge PRIVATE launcher core "${CMAKE_BINARY_DIR}/generated")
        target_link_libraries(test_manager_gauge PRIVATE SDL3::SDL3 tnfs_ui_kit imgui)
        target_compile_options(test_manager_gauge PRIVATE ${TNFS_WARNINGS})
        if(NOT MSVC)
            target_compile_options(test_manager_gauge PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti>)
        endif()
        add_test(NAME manager_gauge COMMAND test_manager_gauge)
    endif()
    if(TARGET tnfs-launcher AND NOT WIN32)   # the Setup page's copy of the CD's files without its window, on made-up files
        add_executable(test_cd_install tests/test_cd_install.c launcher/cd_install.c tests/iso_build.c)
        target_include_directories(test_cd_install PRIVATE launcher tests ${CMAKE_SOURCE_DIR})
        target_link_libraries(test_cd_install PRIVATE tnfs_game SDL3::SDL3)
        if(UNIX AND NOT APPLE)
            target_link_libraries(test_cd_install PRIVATE m)
        endif()
        target_compile_options(test_cd_install PRIVATE ${TNFS_WARNINGS})
        add_test(NAME cd_install COMMAND test_cd_install)
        add_executable(test_setup_cd tests/test_setup_cd.c launcher/setup_cd.c launcher/cd_install.c tests/iso_build.c)
        target_include_directories(test_setup_cd PRIVATE launcher tests ${CMAKE_SOURCE_DIR})
        target_link_libraries(test_setup_cd PRIVATE tnfs_game SDL3::SDL3)
        if(UNIX AND NOT APPLE)
            target_link_libraries(test_setup_cd PRIVATE m)
        endif()
        target_compile_options(test_setup_cd PRIVATE ${TNFS_WARNINGS})
        add_test(NAME setup_cd COMMAND test_setup_cd)
    endif()
    if(TARGET tnfs-launcher AND NOT WIN32)   # the tests are sh scripts
        add_test(NAME data_folder_flow COMMAND sh ${CMAKE_SOURCE_DIR}/tests/data_folder_flow.sh $<TARGET_FILE:tnfs> $<TARGET_FILE:tnfs-launcher>)
        add_test(NAME setup_cd_flow COMMAND sh ${CMAKE_SOURCE_DIR}/tests/setup_cd_flow.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR})
        set_tests_properties(setup_cd_flow PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)
        add_test(NAME manager_pages COMMAND sh ${CMAKE_SOURCE_DIR}/tests/manager_pages.sh $<TARGET_FILE:tnfs-launcher> ${CMAKE_SOURCE_DIR} $<TARGET_FILE:tnfs-launcher-content>)
        # the same on the Manager with every page (Catalogue, Editions, Mods), as a release with them on ships it
        add_test(NAME manager_pages_all COMMAND sh ${CMAKE_SOURCE_DIR}/tests/manager_pages.sh $<TARGET_FILE:tnfs-launcher-catalogue> ${CMAKE_SOURCE_DIR} $<TARGET_FILE:tnfs-launcher-content> all)
        add_test(NAME manager_play COMMAND sh ${CMAKE_SOURCE_DIR}/tests/manager_play.sh $<TARGET_FILE:tnfs-launcher>)
        add_test(NAME manager_data_missing COMMAND sh ${CMAKE_SOURCE_DIR}/tests/manager_data_missing.sh $<TARGET_FILE:tnfs-launcher>)
        add_test(NAME manager_pad COMMAND sh ${CMAKE_SOURCE_DIR}/tests/manager_pad.sh $<TARGET_FILE:tnfs-launcher-content>)
        add_test(NAME manager_sound COMMAND sh ${CMAKE_SOURCE_DIR}/tests/manager_sound.sh $<TARGET_FILE:tnfs-launcher-content>)
        add_test(NAME manager_nav COMMAND sh ${CMAKE_SOURCE_DIR}/tests/manager_nav.sh $<TARGET_FILE:tnfs-launcher-content>)
        add_test(NAME manager_fade COMMAND sh ${CMAKE_SOURCE_DIR}/tests/manager_fade.sh $<TARGET_FILE:tnfs-launcher-content>)
        add_test(NAME manager_keys COMMAND sh ${CMAKE_SOURCE_DIR}/tests/manager_keys.sh $<TARGET_FILE:tnfs-launcher-content>)
        add_test(NAME manager_editions COMMAND sh ${CMAKE_SOURCE_DIR}/tests/manager_editions.sh $<TARGET_FILE:tnfs-launcher-content> $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR})
        add_test(NAME manager_tournaments COMMAND sh ${CMAKE_SOURCE_DIR}/tests/manager_tournaments.sh $<TARGET_FILE:tnfs-launcher-content> $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR})
        add_test(NAME manager_installed COMMAND sh ${CMAKE_SOURCE_DIR}/tests/manager_installed.sh $<TARGET_FILE:tnfs-launcher-content> ${CMAKE_SOURCE_DIR})
        add_test(NAME manager_details COMMAND sh ${CMAKE_SOURCE_DIR}/tests/manager_details.sh $<TARGET_FILE:tnfs-launcher-content> ${CMAKE_SOURCE_DIR})
        add_test(NAME manager_setup COMMAND sh ${CMAKE_SOURCE_DIR}/tests/manager_setup.sh $<TARGET_FILE:tnfs-launcher-content>)
        if(NOT WIN32)
            add_test(NAME manager_setup_launcher COMMAND sh ${CMAKE_SOURCE_DIR}/tests/manager_setup_launcher.sh $<TARGET_FILE:tnfs-launcher>)
            add_test(NAME manager_setup_usage COMMAND sh ${CMAKE_SOURCE_DIR}/tests/manager_setup_usage.sh $<TARGET_FILE:tnfs-launcher>)
            add_test(NAME manager_setup_menu COMMAND sh ${CMAKE_SOURCE_DIR}/tests/manager_setup_menu.sh $<TARGET_FILE:tnfs-launcher>)
            add_test(NAME manager_data_choice COMMAND sh ${CMAKE_SOURCE_DIR}/tests/manager_data_choice.sh $<TARGET_FILE:tnfs-launcher>)
            add_test(NAME manager_data_move COMMAND sh ${CMAKE_SOURCE_DIR}/tests/manager_data_move.sh $<TARGET_FILE:tnfs-launcher> $<TARGET_FILE:test_data_folder>)
            add_test(NAME manager_no_chooser COMMAND sh ${CMAKE_SOURCE_DIR}/tests/manager_no_chooser.sh $<TARGET_FILE:tnfs-launcher>)
        endif()
        if(EXISTS ${CMAKE_SOURCE_DIR}/original/SIMDATA/MISC/AL1.TRI)
            add_test(NAME manager_setup_copy COMMAND sh ${CMAKE_SOURCE_DIR}/tests/manager_setup_copy.sh $<TARGET_FILE:tnfs-launcher> ${CMAKE_SOURCE_DIR}/original)
            add_test(NAME manager_first_play COMMAND sh ${CMAKE_SOURCE_DIR}/tests/manager_first_play.sh $<TARGET_FILE:tnfs-launcher> ${CMAKE_SOURCE_DIR}/original)
            add_test(NAME manager_firstrun_pad COMMAND sh ${CMAKE_SOURCE_DIR}/tests/manager_firstrun_pad.sh $<TARGET_FILE:tnfs-launcher> ${CMAKE_SOURCE_DIR}/original)
            add_test(NAME manager_keys_start COMMAND sh ${CMAKE_SOURCE_DIR}/tests/manager_keys_start.sh $<TARGET_FILE:tnfs-launcher> ${CMAKE_SOURCE_DIR}/original)
        endif()
        add_executable(catalogue_sign tests/catalogue_sign.c)
        target_link_libraries(catalogue_sign PRIVATE tnfs_core)
        target_compile_options(catalogue_sign PRIVATE ${TNFS_WARNINGS})
        find_package(Python3 COMPONENTS Interpreter)
        if(Python3_FOUND)
            add_test(NAME manager_catalogue COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/manager_catalogue.py $<TARGET_FILE:tnfs-launcher-catalogue>
                $<TARGET_FILE:catalogue_sign>)
            add_test(NAME manager_catalogue_hostile COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tests/manager_catalogue_hostile.py $<TARGET_FILE:tnfs-launcher-catalogue>
                $<TARGET_FILE:catalogue_sign>)
            add_test(NAME manager_catalogue_summary COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tests/manager_catalogue_summary.py)
        endif()
    endif()
    if(TARGET test_editor_proc_run)   # C programs with no shell: every system
        add_test(NAME editor_proc_run COMMAND test_editor_proc_run)
        add_test(NAME editor_paths COMMAND test_editor_paths WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    endif()
    if(TARGET tnfs-track-editor AND NOT WIN32)   # the test is a sh script with python3
        add_test(NAME editor_install COMMAND test_editor_install)
        if(EXISTS ${CMAKE_SOURCE_DIR}/original/SIMDATA/CARFAMS/WAGON.CFM)   # Export original car's kit needs a real CFM: the repository's original/ and data/
            add_test(NAME editor_session COMMAND test_editor_session ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)
        else()
            add_test(NAME editor_session COMMAND test_editor_session)
        endif()
        add_test(NAME editor_mask_reload COMMAND test_editor_mask_reload)
        add_test(NAME editor_card_reload COMMAND test_editor_card_reload)
        add_test(NAME editor_kit_textures COMMAND test_editor_kit_textures)
        file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/tests/kit_track_psd)
        add_test(NAME editor_kit_track_psd COMMAND test_editor_kit_track_psd ${CMAKE_BINARY_DIR}/tests/kit_track_psd)
        add_test(NAME editor_dash_own COMMAND test_editor_dash_own)
        add_test(NAME editor_lanes COMMAND test_editor_lanes)
        add_test(NAME editor_road_picture COMMAND test_editor_road_picture ${CMAKE_SOURCE_DIR}/editor/art/GENERIC.FAM)
        add_test(NAME editor_scenery COMMAND test_editor_scenery ${CMAKE_SOURCE_DIR}/editor/art/GENERIC.FAM)
        add_test(NAME editor_heights COMMAND test_editor_heights)
        add_test(NAME editor_fence COMMAND test_editor_fence)
        add_test(NAME editor_project_art COMMAND test_editor_project_art ${CMAKE_SOURCE_DIR}/editor/art/GENERIC.FAM)
        add_test(NAME editor_view COMMAND test_editor_view)
        add_test(NAME editor_slope COMMAND test_editor_slope)
        add_test(NAME editor_car_project COMMAND test_editor_car_project)
        add_test(NAME editor_texture_file COMMAND test_editor_texture_file)
        add_test(NAME editor_car_edit COMMAND test_editor_car_edit)
        add_test(NAME editor_shortcuts COMMAND test_editor_shortcuts)
        add_test(NAME editor_edit_clipboard COMMAND test_editor_edit_clipboard)
        add_test(NAME stretch_colours COMMAND test_stretch_colours)
        add_test(NAME editor_track_undo COMMAND test_editor_track_undo)
        add_test(NAME editor_mask_changes COMMAND test_editor_mask_changes)
        add_test(NAME editor_car_table COMMAND test_editor_car_table ${CMAKE_SOURCE_DIR})
        add_test(NAME editor_psd_convert COMMAND test_editor_psd_convert)
        add_test(NAME psd_job COMMAND test_psd_job)
        add_test(NAME editor_psd COMMAND test_editor_psd)
        add_test(NAME editor_dash_check COMMAND test_editor_dash_check)
        add_test(NAME editor_car_preview COMMAND test_editor_car_preview)
        add_test(NAME editor_car_race COMMAND test_editor_car_race)
        add_test(NAME editor_drive_session COMMAND test_editor_drive_session)
        add_test(NAME editor_drive_state COMMAND test_editor_drive_state)
        add_test(NAME editor_car_race_draws COMMAND test_editor_car_race draws)
        add_test(NAME editor_light_photo COMMAND test_editor_light_photo)
        add_test(NAME editor_light_photo_day COMMAND test_editor_light_photo_day $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original)
        set_tests_properties(editor_light_photo_day PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
        add_test(NAME editor_live_orbit COMMAND test_editor_live_orbit)
        add_test(NAME editor_live_rail COMMAND test_editor_live_rail)
        add_test(NAME editor_pipes_view COMMAND test_editor_pipes_view)
        file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/tests/live_client)
        add_test(NAME editor_live_client COMMAND test_editor_live_client $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original ${CMAKE_BINARY_DIR}/tests/live_client)
        set_tests_properties(editor_live_client PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 300)
        file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/tests/live_conditions)
        add_test(NAME editor_live_conditions COMMAND test_editor_live_conditions $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original ${CMAKE_BINARY_DIR}/tests/live_conditions)
        set_tests_properties(editor_live_conditions PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 300)
        if(TARGET test_editor_live_view)
            file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/tests/live_view)
            add_test(NAME editor_live_view COMMAND test_editor_live_view $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/editor/art/GENERIC.FAM ${CMAKE_BINARY_DIR}/tests/live_view)
            set_tests_properties(editor_live_view PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 300)
        endif()
        add_test(NAME editor_light_drive COMMAND test_editor_light_drive)
        add_test(NAME editor_light_flow COMMAND test_editor_light_flow ${CMAKE_SOURCE_DIR})
        add_test(NAME editor_light_compare COMMAND test_editor_light_compare ${CMAKE_SOURCE_DIR})
        add_test(NAME editor_car_export COMMAND test_editor_car_export ${CMAKE_SOURCE_DIR}/data)
        add_test(NAME editor_duplicate COMMAND test_editor_duplicate)
        add_test(NAME editor_car_new_kit COMMAND test_editor_car_new_kit ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)
        add_test(NAME editor_car_base_diff COMMAND test_editor_car_base_diff)
        add_test(NAME editor_car_handling COMMAND test_editor_car_handling)
        set_tests_properties(editor_car_handling PROPERTIES TIMEOUT 120)
        add_test(NAME editor_car_physics_from COMMAND test_editor_car_physics_from ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)
        set_tests_properties(editor_car_physics_from PROPERTIES TIMEOUT 300)
        set_tests_properties(editor_car_new_kit PROPERTIES TIMEOUT 300)
        add_test(NAME editor_model_import COMMAND test_editor_model_import ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data ${CMAKE_SOURCE_DIR}/tests/car_import)
        set_tests_properties(editor_model_import PROPERTIES TIMEOUT 300)
        add_test(NAME editor_original_track_export COMMAND test_editor_original_track_export ${CMAKE_SOURCE_DIR}/original)
        set_tests_properties(editor_original_track_export PROPERTIES TIMEOUT 300)
        add_test(NAME editor_mask_edit COMMAND test_editor_mask_edit ${CMAKE_SOURCE_DIR}/data ${CMAKE_SOURCE_DIR}/original)
        add_test(NAME editor_art_refresh COMMAND test_editor_art_refresh ${CMAKE_SOURCE_DIR}/editor/art/GENERIC.FAM)
        add_test(NAME editor_window_fit COMMAND test_editor_window_fit)
        add_test(NAME editor_path_elide COMMAND test_editor_path_elide)
        add_test(NAME editor_idle COMMAND test_editor_idle)
        add_test(NAME editor_status_log COMMAND test_editor_status_log)
        add_test(NAME editor_kit_look_drive COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_kit_look_drive.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR})   # a new car's Look step: its Drive panel opens the Drive window
        add_test(NAME editor_project_bar COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_project_bar.sh $<TARGET_FILE:tnfs-track-editor>)   # the project bar under the menu bar: Undo and Redo with their reasons, the Deliver menu
    add_test(NAME editor_limits_text COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_limits_text.sh $<TARGET_FILE:tnfs-track-editor>)   # the limits' rule lines at the top of Problems wrap inside it
    add_test(NAME editor_track_warning_links COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_track_warning_links.sh $<TARGET_FILE:tnfs-track-editor>)   # a track warning opens the step where it is fixed
    if(TARGET test_editor_live_view)
        add_test(NAME editor_live_view_panel COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_live_view_panel.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR})   # the Live view window: start, an edit shown, stop
        set_tests_properties(editor_live_view_panel PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 300)
        add_test(NAME editor_live_view_kit COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_live_view_kit.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs> $<TARGET_FILE:test_editor_aw6_import> ${CMAKE_SOURCE_DIR})   # the Live view of a copy of a CD track and of an imported one
        add_test(NAME editor_live_view_retouch COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_live_view_retouch.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR})   # the Live view of a track Retouch: a light edit shown without Save
        set_tests_properties(editor_live_view_kit PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 900)
        set_tests_properties(editor_live_view_retouch PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
        add_test(NAME editor_retouch_drive COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_retouch_drive.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR})   # the one Drive window of a track Retouch
        set_tests_properties(editor_retouch_drive PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
    endif()
    add_test(NAME editor_drive_default COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_drive_default.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR})   # the Drive window of a project with no kept choice has it picked
    add_test(NAME editor_gameplay_step COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_gameplay_step.sh $<TARGET_FILE:tnfs-track-editor>)   # the Gameplay step: its keys reach project.ini and the piece
    add_test(NAME editor_circuit COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_circuit.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR}/data)   # M9 PR5: a circuit made, closed, built and its laps set in Studio
    add_test(NAME editor_card_fields COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_card_fields.sh $<TARGET_FILE:tnfs-track-editor>)   # the Card step of an own track: name, author, description and licence reach project.ini and the piece
    add_test(NAME editor_import_card COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_import_card.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:test_editor_aw6_import> ${CMAKE_SOURCE_DIR})   # the Card of an imported track: name, description and times of day typed, saved and built
    add_test(NAME editor_project_steps COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_project_steps.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR})   # the project bar under the menu bar: Undo and Redo with their reasons, the Deliver menu
    add_test(NAME editor_scenery_window COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_scenery_window.sh $<TARGET_FILE:tnfs-track-editor>)   # the window's path of the objects beside the road
    add_test(NAME editor_own_pictures COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_own_pictures.sh $<TARGET_FILE:tnfs-track-editor>)   # a from-scratch track's Pictures tab
    add_test(NAME editor_own_sky COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_own_sky.sh $<TARGET_FILE:tnfs-track-editor>)   # a from-scratch track's Sky tab
        add_test(NAME editor_log_flow COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_log_flow.sh $<TARGET_FILE:tnfs-track-editor>)   # Studio's log: the actions, a refusal and its reason
        add_test(NAME editor_status_bar COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_status_bar.sh $<TARGET_FILE:tnfs-track-editor>)   # the status bar in the user's flows: messages, a job running, a stall
        add_test(NAME editor_library_retouch_ui COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_library_retouch.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR} $<TARGET_FILE:make_fake_tri>)   # one row for a Retouch and its working copy
        add_test(NAME editor_library_filter COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_library_filter.sh $<TARGET_FILE:tnfs-track-editor>)   # the Library's Origin filter
        add_test(NAME editor_quit_question COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_quit_question.sh $<TARGET_FILE:tnfs-track-editor>)   # asking to quit: to the front, and the question's size
        add_test(NAME editor_library_dblclick COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_library_dblclick.sh $<TARGET_FILE:tnfs-track-editor>)   # a double click on a project opens it
        add_test(NAME editor_library_slow COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_library_slow.sh $<TARGET_FILE:tnfs-track-editor>)   # the start screen draws while the workspace is still being read
        add_test(NAME editor_library_open_slow COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_library_open_slow.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:make_fake_tri>)   # Open from the library: off the window's thread, a waiting modal
        add_test(NAME editor_own_track_build_slow COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_own_track_build_slow.sh $<TARGET_FILE:tnfs-track-editor>)   # an own track's Zip builds it off the window's thread
        add_test(NAME editor_main_screen COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_main_screen.sh $<TARGET_FILE:tnfs-track-editor>)   # the start screen: left column, cards or list, Continue
        add_test(NAME editor_start_menu COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_start_menu.sh $<TARGET_FILE:tnfs-track-editor>)   # a start with no project shows the main menu, never the last project
        add_test(NAME editor_animated_panels COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_animated_panels.sh ${CMAKE_SOURCE_DIR})   # a panel drawn from the clock is named in app_animating
        add_test(NAME editor_selection COMMAND test_editor_selection)
        add_test(NAME editor_point_ops COMMAND test_editor_point_ops)
        add_test(NAME editor_workspace COMMAND test_editor_workspace)
        add_test(NAME editor_sources COMMAND test_editor_sources)
        add_test(NAME editor_aw6 COMMAND test_editor_aw6)
        add_test(NAME editor_aw6_import COMMAND test_editor_aw6_import ${CMAKE_SOURCE_DIR})
        add_test(NAME editor_provenance COMMAND test_editor_provenance)
        add_test(NAME editor_format2 COMMAND test_editor_format2)
        add_test(NAME track_kit_circuit_lib COMMAND test_track_kit_circuit)
        add_test(NAME editor_library COMMAND test_editor_library)
        add_test(NAME editor_project_files COMMAND test_editor_project_files)
        add_test(NAME editor_police_cars COMMAND test_editor_police_cars)
        add_test(NAME editor_library_retouch COMMAND test_editor_library_retouch)
        add_test(NAME editor_trash COMMAND test_editor_trash)
        add_test(NAME editor_wizard COMMAND test_editor_wizard)
        add_test(NAME editor_import_wizard COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_import_wizard.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:test_editor_aw6_import> ${CMAKE_SOURCE_DIR})   # Import on My projects, over a synthetic disc and CD
        set_tests_properties(editor_import_wizard PROPERTIES TIMEOUT 300)
        add_test(NAME editor_import_nfs3 COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_import_nfs3.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:test_nfs3> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)   # Import on My projects: the NFS III tab
        set_tests_properties(editor_import_nfs3 PROPERTIES TIMEOUT 300)
        add_test(NAME editor_import_gt2 COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_import_gt2.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:gt2_disc_write> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)   # Import on My projects: the Gran Turismo 2 tab
        set_tests_properties(editor_import_gt2 PROPERTIES TIMEOUT 300)
        add_test(NAME editor_import_nfs3_track COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_import_nfs3_track.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:test_nfs3_road> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)   # Import on My projects: the NFS III tracks tab
        set_tests_properties(editor_import_nfs3_track PROPERTIES TIMEOUT 300)
        add_test(NAME editor_import_hs_track COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_import_hs_track.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:test_hs_road> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)   # the same tab with a High Stakes disc
        set_tests_properties(editor_import_hs_track PROPERTIES TIMEOUT 300)
        add_test(NAME editor_import_nfs2_track COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_import_nfs2_track.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:test_nfs2_road> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data $<TARGET_FILE:tnfs-studio>)   # the same tab with a NFS II SE disc
        set_tests_properties(editor_import_nfs2_track PROPERTIES TIMEOUT 300)
        add_test(NAME editor_import_nfs2 COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_import_nfs2.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:test_nfs2_model> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data $<TARGET_FILE:test_nfs2>)   # Import on My projects: the NFS II SE cars tab
        set_tests_properties(editor_import_nfs2 PROPERTIES TIMEOUT 300)
        add_test(NAME editor_import_od1 COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_import_od1.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:od1_disc> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)   # Import on My projects: the Over Drivin' tab
        set_tests_properties(editor_import_od1 PROPERTIES TIMEOUT 300)
        add_test(NAME editor_catalogue COMMAND test_editor_catalogue)
        add_test(NAME editor_track_kit COMMAND test_editor_track_kit)
        add_test(NAME kit_unsaved COMMAND test_kit_unsaved)
        add_test(NAME editor_kit_art COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_kit_art.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs-studio> $<TARGET_FILE:test_editor_kit_art> $<TARGET_FILE:test_editor_kit_track_psd>)
        set_tests_properties(editor_kit_art PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
        add_test(NAME editor_kit_sky_panel COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_kit_sky.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs-studio>)
        set_tests_properties(editor_kit_sky_panel PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
        add_test(NAME editor_kit_plan COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_kit_plan.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs-studio> $<TARGET_FILE:test_editor_kit_plan>)
        set_tests_properties(editor_kit_plan PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
        add_test(NAME editor_kit_gameplay COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_kit_gameplay.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs-studio>)
        set_tests_properties(editor_kit_gameplay PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
        add_test(NAME editor_kit_card COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_kit_card.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs-studio>)   # a whole track's card typed in the window
        set_tests_properties(editor_kit_card PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
        add_test(NAME editor_kit_catalogue COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_kit_catalogue.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs-studio>)   # Deliver > Catalogue on a clone
        set_tests_properties(editor_kit_catalogue PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
        add_test(NAME editor_own_drive_here COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_own_drive_here.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs-studio>)   # Drive from here on a from-scratch track
        set_tests_properties(editor_own_drive_here PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
        add_test(NAME editor_kit_scenery COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_kit_scenery.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs-studio>)
        set_tests_properties(editor_kit_scenery PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
        add_test(NAME editor_kit_check COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_kit_check.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs-studio>)
        set_tests_properties(editor_kit_check PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
        add_test(NAME editor_kit_drive_panel COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_kit_drive_panel.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs-studio>)
        set_tests_properties(editor_kit_drive_panel PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
        add_test(NAME track_kit_object COMMAND sh ${CMAKE_SOURCE_DIR}/tests/track_kit_object.sh $<TARGET_FILE:tnfs-studio> $<TARGET_FILE:test_track_kit_object>)
        set_tests_properties(track_kit_object PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
        add_test(NAME editor_kit_light COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_kit_light.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs-studio>)
        set_tests_properties(editor_kit_light PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
        add_test(NAME editor_kit_reshape COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_kit_reshape.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs-studio> $<TARGET_FILE:test_editor_kit_reshape>)
        set_tests_properties(editor_kit_reshape PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
        add_test(NAME editor_original_track COMMAND test_editor_original_track)
        add_test(NAME editor_track_mask_make_psd COMMAND test_editor_track_mask_make_psd)
        add_test(NAME editor_dash_psd COMMAND test_editor_dash_psd)
        add_test(NAME editor_track_masks COMMAND test_editor_track_masks)
        add_test(NAME editor_tweak_emptied_mask COMMAND test_editor_tweak_emptied_mask)
        add_test(NAME editor_tweak_pipes COMMAND test_editor_tweak_pipes)
        if(EXISTS "${CMAKE_SOURCE_DIR}/original/SIMDATA")
            add_test(NAME editor_track_tex COMMAND test_editor_track_tex ${CMAKE_SOURCE_DIR}/original)   # the textures of a CD track: needs the game files
        endif()
        add_test(NAME editor_key_ops COMMAND test_editor_key_ops)
        add_test(NAME editor_key_scope COMMAND test_editor_key_scope)
        add_test(NAME editor_arc_block COMMAND test_editor_arc_block)
        add_test(NAME editor_model_view COMMAND test_editor_model_view)
        add_test(NAME editor_race_colours COMMAND test_editor_race_colours)
        add_test(NAME colour_row_diff COMMAND test_colour_row_diff)
        add_test(NAME editor_psd_stale COMMAND test_editor_psd_stale)
        add_test(NAME editor_race_sheet COMMAND test_editor_race_sheet)
        add_test(NAME editor_verge COMMAND test_editor_verge)
        add_test(NAME editor_track_help COMMAND test_editor_track_help)
        add_test(NAME editor_value_help COMMAND test_editor_value_help)
        add_test(NAME generic_art_shades COMMAND test_generic_art_shades ${CMAKE_SOURCE_DIR}/editor/art/GENERIC.FAM)
        add_test(NAME editor_game_find COMMAND test_editor_game_find)
        foreach(part a b c d e)   # the editor on track projects in five parts side by side (tests/editor_headless_track.sh says which is which)
            add_test(NAME editor_headless_track_${part} COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_headless_track.sh $<TARGET_FILE:tnfs-track-editor> ${part})
            set_tests_properties(editor_headless_track_${part} PROPERTIES TIMEOUT 900)
        endforeach()
        add_test(NAME editor_headless_gate_log COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_headless_gate_log.sh)
        add_test(NAME editor_headless_car_a COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_headless_car.sh $<TARGET_FILE:tnfs-track-editor> a)
        add_test(NAME editor_headless_car_b COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_headless_car.sh $<TARGET_FILE:tnfs-track-editor> b)
        add_test(NAME editor_headless_car_c COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_headless_car.sh $<TARGET_FILE:tnfs-track-editor> c)
        add_test(NAME editor_headless_car_d COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_headless_car.sh $<TARGET_FILE:tnfs-track-editor> d)
        add_test(NAME editor_headless_car_e COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_headless_car.sh $<TARGET_FILE:tnfs-track-editor> e)
        add_test(NAME editor_card_ids COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_card_ids.sh $<TARGET_FILE:tnfs-track-editor>)   # no two rows of the car card's lists share an ID: the mouse swept over them
        add_test(NAME editor_card_ids_sabotage COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_card_ids.sh $<TARGET_FILE:tnfs-track-editor> sabotage)   # the same sweep must fail when they do
        set_tests_properties(editor_card_ids editor_card_ids_sabotage PROPERTIES TIMEOUT 300)
        add_test(NAME editor_photo_thumbs COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_photo_thumbs.sh $<TARGET_FILE:tnfs-track-editor>)   # the Showcase photos' small views: one per file, following it, opening large
        set_tests_properties(editor_photo_thumbs PROPERTIES TIMEOUT 300)
        add_test(NAME editor_headless_pace COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_headless_pace.sh $<TARGET_FILE:tnfs-track-editor>)   # a headless run's frames are about 16 ms apart, no less and not much more
        set_tests_properties(editor_headless_pace PROPERTIES TIMEOUT 120)
        add_test(NAME editor_car_panel_clicks COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_car_panel_clicks.sh $<TARGET_FILE:tnfs-track-editor>)   # the car panels clicked: a colour name typed, Up, Down, Add color, Remove, Copy to game repo and its window, on the Diablo and the NSX
        set_tests_properties(editor_car_panel_clicks PROPERTIES TIMEOUT 300)
        add_test(NAME editor_sound_step COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_sound_step.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR} $<TARGET_FILE:tnfs>)   # the car's Sound step: pick, save, Listen
        set_tests_properties(editor_sound_step PROPERTIES TIMEOUT 300)
        add_test(NAME editor_car_step_views COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_car_step_views.sh $<TARGET_FILE:tnfs-track-editor>)   # the car's Card, Handling and Sound steps each show their own rows
        set_tests_properties(editor_car_step_views PROPERTIES TIMEOUT 600)
        add_test(NAME editor_problem_step COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_problem_step.sh $<TARGET_FILE:tnfs-track-editor>)   # a car's finding in Problems goes to its step
        set_tests_properties(editor_problem_step PROPERTIES TIMEOUT 300)
        add_test(NAME editor_changes_base COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_changes_base.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR})   # Changes vs base: what a car clone changed, and a click to the step that edits it
        set_tests_properties(editor_changes_base PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        add_test(NAME editor_handling_step COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_handling_step.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR})   # the Handling step's editor: a slider writes its own row, Undo and Redo, the gears the car has
        set_tests_properties(editor_handling_step PROPERTIES TIMEOUT 600)
        add_test(NAME editor_trace_light COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_trace_light.sh $<TARGET_FILE:tnfs-track-editor>)   # the Light step of an own track: the default file, a tunnel lamp saved, the built piece holds it
        set_tests_properties(editor_trace_light PROPERTIES TIMEOUT 300)
        add_test(NAME editor_car_two_originals COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_car_two_originals.sh $<TARGET_FILE:tnfs-track-editor>)   # the Diablo and the NSX through Copy to game repo: colours, masks, dash masks, from fixture kits
        set_tests_properties(editor_car_two_originals PROPERTIES TIMEOUT 300)
        add_test(NAME editor_new_car COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_new_car.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR})
        set_tests_properties(editor_new_car PROPERTIES TIMEOUT 600)
        add_test(NAME editor_empty_car COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_empty_car.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs-studio> $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR})
        set_tests_properties(editor_empty_car PROPERTIES TIMEOUT 600)
        add_test(NAME editor_empty_car_shipped COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_empty_car_shipped.sh $<TARGET_FILE:tnfs-track-editor>)
        set_tests_properties(editor_empty_car_shipped PROPERTIES TIMEOUT 600)
        add_test(NAME editor_clone COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_clone.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR})
        set_tests_properties(editor_clone PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 1200)   # 16 editor runs: 563 s with the sanitizers on the Intel Mac runner, more on a slow one
        add_test(NAME editor_library_open_retouch COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_library_open_retouch.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR})
        set_tests_properties(editor_library_open_retouch PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
        add_test(NAME editor_tweak_zip_slow COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_tweak_zip_slow.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR})
        set_tests_properties(editor_tweak_zip_slow PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
        add_test(NAME editor_tweak_check_slow COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_tweak_check_slow.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR})
        set_tests_properties(editor_tweak_check_slow PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
        add_test(NAME editor_kit_folders COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_kit_folders.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR})
        set_tests_properties(editor_kit_folders PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
        add_test(NAME editor_clone_circuit COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_clone_circuit.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR})
        set_tests_properties(editor_clone_circuit PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
        add_test(NAME editor_track_kit_circuit COMMAND sh ${CMAKE_SOURCE_DIR}/tests/track_kit_circuit.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs-studio> ${CMAKE_SOURCE_DIR}/data)
        set_tests_properties(editor_track_kit_circuit PROPERTIES TIMEOUT 300)
        add_test(NAME editor_model_import_window COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_model_import.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR})
        set_tests_properties(editor_model_import_window PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
        add_test(NAME editor_model_textures_window COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_model_textures.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR})
        set_tests_properties(editor_model_textures_window PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
        add_test(NAME editor_kit_skins COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_kit_skins.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR})   # a car kit's skins: new, show, delete
        set_tests_properties(editor_kit_skins PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
        add_test(NAME editor_catalogue_window COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_catalogue.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR})
        set_tests_properties(editor_catalogue_window PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
        add_test(NAME editor_car_pipes COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_car_pipes.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR})   # a kit car's exhaust pipes placed and written to mod.ini
        set_tests_properties(editor_car_pipes PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 300)
        add_test(NAME editor_car_popup COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_car_popup.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR})   # a kit car's drawn pop-up headlights marked on the car and written to mod.ini
        set_tests_properties(editor_car_popup PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 300)
        add_test(NAME editor_car_radar COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_car_radar.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR})   # a kit car's radar detector placed on the dash and written to mod.ini
        set_tests_properties(editor_car_radar PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 300)
        add_test(NAME editor_car_wide_dash COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_car_wide_dash.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR} $<TARGET_FILE:test_wide_dash>)
        set_tests_properties(editor_car_wide_dash PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 300)
        add_test(NAME editor_car_dash_new COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_car_dash_new.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR} $<TARGET_FILE:test_dash_spec>)
        set_tests_properties(editor_car_dash_new PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 300)
        add_test(NAME editor_car_licence COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_car_licence.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR})   # the licence picked on a kit car's card reaches mod.ini
        set_tests_properties(editor_car_licence PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 300)
        add_test(NAME editor_files_panel COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_files_panel.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR})
        set_tests_properties(editor_files_panel PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
        add_test(NAME editor_own_files COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_own_files.sh $<TARGET_FILE:tnfs-track-editor>)   # the Files panel of a from-scratch track
        set_tests_properties(editor_own_files PROPERTIES TIMEOUT 600)
        add_test(NAME editor_zip_table COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_zip_table.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR} $<TARGET_FILE:tnfs>)
        set_tests_properties(editor_zip_table PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
        foreach(part a b c d)   # the Model window's flows in four parts side by side: enlarge and the switches, the pictures, the layouts and auto-rotate, the side view and colour changes
            add_test(NAME editor_model_flow_${part} COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_model_flow.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR} ${part})
            set_tests_properties(editor_model_flow_${part} PROPERTIES TIMEOUT 900 SKIP_RETURN_CODE 77)
        endforeach()
        add_test(NAME editor_installed_mod COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_installed_mod.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR})   # Studio refuses an installed mod's folder and writes nothing in it
        set_tests_properties(editor_installed_mod PROPERTIES TIMEOUT 300)
        if(APPLE AND NOT CMAKE_C_FLAGS MATCHES "-fsanitize")   # the UI thread's file calls at rest are counted by a dylib put in front of the editor (tests/io_count.c); not in a sanitizer build: its runtime must come first
            add_library(tnfs_io_count SHARED tests/io_count.c)
            if(EXISTS ${CMAKE_SOURCE_DIR}/original)   # needs a real car: exported from the game's files
                add_test(NAME editor_ui_io_paint COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_ui_io_paint.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs_io_count> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)
                set_tests_properties(editor_ui_io_paint PROPERTIES TIMEOUT 300)
            endif()
            add_test(NAME editor_ui_io COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_ui_io.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:make_test_psd> $<TARGET_FILE:tnfs_io_count>)
            set_tests_properties(editor_ui_io PROPERTIES TIMEOUT 300)
            add_test(NAME editor_ui_io_light COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_ui_io_light.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:make_fake_tri> $<TARGET_FILE:tnfs_io_count>)
            set_tests_properties(editor_ui_io_light PROPERTIES TIMEOUT 300)
            add_test(NAME editor_ui_io_start COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_ui_io_start.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs_io_count>)
            set_tests_properties(editor_ui_io_start PROPERTIES TIMEOUT 300)
        endif()
        add_test(NAME editor_export_track COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_export_track.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR})
        set_tests_properties(editor_export_track PROPERTIES TIMEOUT 600)
        add_test(NAME editor_own_track_masks COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_own_track_masks.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR} $<TARGET_FILE:make_test_psd>)
        set_tests_properties(editor_own_track_masks PROPERTIES TIMEOUT 600)
        set_tests_properties(editor_headless_car_a PROPERTIES TIMEOUT 900)
        set_tests_properties(editor_headless_car_b PROPERTIES TIMEOUT 900)
        set_tests_properties(editor_headless_car_c PROPERTIES TIMEOUT 900)
        set_tests_properties(editor_headless_car_d PROPERTIES TIMEOUT 900)
        set_tests_properties(editor_headless_car_e PROPERTIES TIMEOUT 900)
        add_test(NAME editor_layout_reset COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_layout_reset.sh $<TARGET_FILE:tnfs-track-editor>)   # Window > Reset layout gives the first run's dock back
        set_tests_properties(editor_layout_reset PROPERTIES TIMEOUT 120)
        add_test(NAME editor_dividers COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_dividers.sh $<TARGET_FILE:tnfs-track-editor>)   # the dock dividers are wide enough to take
        set_tests_properties(editor_dividers PROPERTIES TIMEOUT 300)
        foreach(part a b c d e f)   # the Track light window headless, six parts side by side (alone the one run took ten minutes: the editor paints a frame in software here): a window, views and the panel's other widgets; more views, the HUD and Copy to; tunnels/sun/clicks, colour and what is refused; lamps and kinds; tunnel cells; the moments' columns and the sun sliders
            add_test(NAME editor_light_window_${part} COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_light_window.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR} $<TARGET_FILE:make_fake_tri> ${part})
            set_tests_properties(editor_light_window_${part} PROPERTIES TIMEOUT 900)
        endforeach()
        add_test(NAME editor_light_tables COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_light_tables.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:make_fake_tri>)   # the Track light tables at 1280 px: no column narrower than it needs, a drag of a header's border widens one, the width survives a restart
        set_tests_properties(editor_light_tables PROPERTIES TIMEOUT 300)
        add_test(NAME editor_light_pools COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_light_pools.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:make_fake_tri> ${CMAKE_SOURCE_DIR}/data/track_masks/TR3/slot_19.png)   # Reach and Lamps shaded in the Tunnels table where no lamp texture makes them act
        set_tests_properties(editor_light_pools PROPERTIES TIMEOUT 300)
        add_test(NAME editor_light_rows_window COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_light_rows.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:make_fake_tri>)   # the Track light window's Rows grid: made rows, a dragged cell, focus, Revert, the copies
        set_tests_properties(editor_light_rows_window PROPERTIES TIMEOUT 300)
        add_test(NAME editor_light_band_window COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_light_band.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:make_fake_tri>)   # the band under the photo: the cells are the light of the file, a click moves the photo
        set_tests_properties(editor_light_band_window PROPERTIES TIMEOUT 300)
        add_test(NAME editor_original_track_flow_a COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_original_track.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR} $<TARGET_FILE:make_test_psd> $<TARGET_FILE:make_fake_tri> a)   # original tracks in a workspace, part a: add the 16, old workspace, open one, publish its light
        set_tests_properties(editor_original_track_flow_a PROPERTIES TIMEOUT 900)
        add_test(NAME editor_original_track_flow_b COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_original_track.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR} $<TARGET_FILE:make_test_psd> $<TARGET_FILE:make_fake_tri> b)   # part b: test drive and the 854 px layout
        set_tests_properties(editor_original_track_flow_b PROPERTIES TIMEOUT 900)
        add_test(NAME editor_original_track_flow_c COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_original_track.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR} $<TARGET_FILE:make_test_psd> $<TARGET_FILE:make_fake_tri> c)   # part c: masks, publish, photos and the open window's poll
        set_tests_properties(editor_original_track_flow_c PROPERTIES TIMEOUT 900)
        add_test(NAME editor_original_track_flow_d COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_original_track.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR} $<TARGET_FILE:make_test_psd> $<TARGET_FILE:make_fake_tri> d)   # part d: PNGs edited by hand and Update this mask
        set_tests_properties(editor_original_track_flow_d PROPERTIES TIMEOUT 900)
        add_test(NAME editor_original_track_flow_e COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_original_track.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR} $<TARGET_FILE:make_test_psd> $<TARGET_FILE:make_fake_tri> e)   # part e: the masks buttons, the repo folder, main menu, the real CD's textures
        set_tests_properties(editor_original_track_flow_e PROPERTIES TIMEOUT 900)
        add_test(NAME editor_game_repo_enables COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_game_repo_enables.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:make_fake_tri>)   # a Studio with no game data folder of its own: File > Game repo folder... enables Add originals and Open original track
        set_tests_properties(editor_game_repo_enables PROPERTIES TIMEOUT 300)
        add_test(NAME editor_developer_mode COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_developer_mode.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:make_fake_tri>)   # developer mode: the Settings checkbox, kept in workspace.txt; the game repo row and Deliver > Game repo only with it
        set_tests_properties(editor_developer_mode PROPERTIES TIMEOUT 300)
        add_test(NAME editor_settings_first_run COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_settings_first_run.sh $<TARGET_FILE:tnfs-track-editor>)   # Edit tweak step 3: the three doors, the first start's question about the game, File > Settings
        set_tests_properties(editor_settings_first_run PROPERTIES TIMEOUT 300)
        add_test(NAME editor_tilde_paths COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_tilde_paths.sh $<TARGET_FILE:tnfs-track-editor>)   # ~ and $HOME in the command line's folders; a missing folder is named
        set_tests_properties(editor_tilde_paths PROPERTIES TIMEOUT 300)
        add_test(NAME editor_missing_data_status COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_missing_data_status.sh $<TARGET_FILE:tnfs-track-editor>)   # no game data folder found at start: the status names it and File > Settings
        set_tests_properties(editor_missing_data_status PROPERTIES TIMEOUT 300)
        add_test(NAME editor_ui_words COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_ui_words.sh ${CMAKE_SOURCE_DIR})   # words Studio never shows ("GIMP")
        add_test(NAME editor_loose_text COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_loose_text.sh ${CMAKE_SOURCE_DIR})   # no loose explanatory text in the car and Track light panels: (?) or a tooltip
        add_test(NAME editor_game_lookup COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_game_lookup.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR}/editor/art/GENERIC.FAM)
        set_tests_properties(editor_game_lookup PROPERTIES TIMEOUT 300)
        add_test(NAME editor_bundle COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_bundle.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR}/editor/art/GENERIC.FAM)
        set_tests_properties(editor_bundle PROPERTIES TIMEOUT 300)
    endif()
    if(NOT WIN32)
        add_test(NAME try_online_local COMMAND ${CMAKE_COMMAND} -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/try_online_local -P ${CMAKE_SOURCE_DIR}/tests/try_online_local.cmake)
    endif()
    foreach(name psd_mask kit_textures wide_dash live_wire live_frame qfs qfs_encode car_piece track_piece mesh_layout mesh_build shpi_build shpi_flat cfm_build car_import_layout obj_read car_steer car_check_wheels car_texture car_import car_kit_banks car_kit car_resize car_texture_add doc fsh ffn ico chunk mesh pbs pdn car_ai bnk tri tri_write tri_reverse tri_upgrade tsv png fileset shpi_exchange table_exchange tri_exchange wav engine_wav bnk_exchange mesh_exchange mesh_blender resource_exchange validate modpath slots track_gen track_frame psx_bigf psx_vag od1 od1_mesh od1_bank od1_dash od1_cockpit nfs3_dash nfs2_dash hs_dash cockpit_make dash_spec car_bank_walk update_check usage zip patch mod_ini mod_ini_set mod_check mod_expand mod_no_cd mod_install edition_ini tournament_ini card_art stock_content track_turned track_trace track_sides track_trace_sides track_trace_bank track_lanes track_trace_lanes track_trace_height track_trace_profile track_trace_fence track_trace_stretch track_trace_strip track_ring track_scenery track_object track_dress road_reshape road_path road_redraw nfs3_road nfs3_sky nfs2_road nfs2_trk nfs2_art nfs2_objects nfs2_pick nfs2_place nfs3_frd nfs3_marks nfs3_objects nfs3_surface hs_road hs_banks fmm)
        add_executable(test_${name} tests/test_${name}.c)
        target_link_libraries(test_${name} PRIVATE tnfs_core)
        target_compile_options(test_${name} PRIVATE ${TNFS_WARNINGS})
        add_test(NAME ${name} COMMAND test_${name})
    endforeach()
    target_sources(test_car_import PRIVATE tests/car_import_fixtures.c tests/car_import_obj.c tests/car_import_raw.c tests/car_import_paint.c)
    target_sources(test_mod_no_cd PRIVATE game/sys/data_manifest.c)   # the wizard's key files, against the table of the CD's files
    target_include_directories(test_mod_no_cd PRIVATE ${CMAKE_SOURCE_DIR})
    add_test(NAME release_assets COMMAND sh ${CMAKE_SOURCE_DIR}/tests/release_assets.sh WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})   # the release workflows and the Windows packer agree on the files one release offers
    add_test(NAME update_test_untagged COMMAND sh ${CMAKE_SOURCE_DIR}/tests/update_test_untagged.sh ${CMAKE_SOURCE_DIR})   # the update test jobs drop the tags at HEAD before configuring: main's tip is a tag after a release, which the guard refuses
    set_tests_properties(update_test_untagged PROPERTIES SKIP_RETURN_CODE 77)   # skips (77) only without git
    foreach(name catalogue_index catalogue_sig)
        add_executable(test_${name} tests/test_${name}.c)
        target_link_libraries(test_${name} PRIVATE tnfs_core)
        target_compile_options(test_${name} PRIVATE ${TNFS_WARNINGS})
    endforeach()
    add_test(NAME catalogue_index COMMAND test_catalogue_index)
    add_test(NAME catalogue_sig COMMAND test_catalogue_sig ${CMAKE_SOURCE_DIR}/tests/catalogue)   # the index's signature, as openssl makes it
    add_executable(psd_masks_check tests/psd_masks_check.c)   # not a test: our PSDs against data/car_masks and data/dash_masks (psd_masks_check <art/tnfs-masks> <data>)
    target_link_libraries(psd_masks_check PRIVATE tnfs_core)
    target_compile_options(psd_masks_check PRIVATE ${TNFS_WARNINGS})
    add_executable(psd_track_masks_check tests/psd_track_masks_check.c)   # not a test: our track PSDs against data/track_masks (psd_track_masks_check <art/tnfs-masks/tracks> <data/track_masks>)
    target_link_libraries(psd_track_masks_check PRIVATE tnfs_core)
    target_compile_options(psd_track_masks_check PRIVATE ${TNFS_WARNINGS})
    add_executable(test_png_inflate tests/test_png_inflate.c)
    target_link_libraries(test_png_inflate PRIVATE tnfs_core)
    target_compile_options(test_png_inflate PRIVATE ${TNFS_WARNINGS})
    add_test(NAME png_inflate COMMAND test_png_inflate ${CMAKE_SOURCE_DIR}/tests/png)
foreach(name track_shade track_light_engine_file replay_vhs car_horn hud_place wheel_forces spikes police_radio give_way replay_fine fine_queue fine_steer added_gallery_tints view_floor input_stand_in_start cd_args net_udp_log log_path net_input_checks large_file car_flat_paint first_profile dialog_text car_livery_unlamp track_light_mirror port_old_files car_registry car_lights ai_added car_list content_rows track_list track_pick car_looks picture_palette added_card text_wrap added_gallery gallery_layout mech_figures gallery_photo gallery_setup lunar_art lunar_card lunar_pause lunar_speech car_figures replay_label replay_bare replay_controls_pad race_keys_cycle replay_track car_registry_race car_registry_names car_registry_saves replay_cars band_textures single_rival palette race_settings config_dat sky_ring quad object_mappers flat palette_match music_reader net_udp net_udp_service replay_image tgv_frame win_movie port_settings port_settings_values port_settings_session screen_layout backdrop graphics_plus page_keys controls_plus port_controls control_banks control_map steer_curve port_extras extras_apply race_records race_records_added race_records_tracks records_import records_glue_load records_glue_import records_route track_select_plus extras_menu extras_background extras_layout extras_fade extras_focus options_extras track_near race_pause_resume_esc race_replay_esc race_replay_resume track_palette_repair race_music_stop mirror_and_rally graphics_polish fam_mirror config_bgnd object3d_mirror raster_golden car_scene object3d_both_sides object3d_close_houses race_keys_free text_soft graphics_own graphics_own_modes graphics_own_light f3_ultra title_art item_art page_arrows ui_kit pad_keyboard_input pad_keyboard_draw pad_keyboard port_log speed_units best_times best_times_pages start_keys race_forces results_marks standings_cheats lunar_springs lunar_gravity intro_path intro_skip intro_order race_horn_voice replay_sound_next_race replay_launch pad_and_keys joy_pad menu_song dash_box mirror_rows tall_target free_laps free_laps_guards second_livery car_variant car_paint car_repaint car_mask night_golden car_night night_tone car_mask_class car_mask_files track_mask car_pipes car_popup car_stem car_paint_cfm car_black_paint car_colours car_paint_dash showcase_variants track_node_light tunnel_gradient_walls tunnel_lamp_textures remap_mode psx_lgs psx_sky psx_sky_bitmap weather track_select_screen car_shine car_envmap object3d_normals sky_stretch car_distance difficulty light_synth lamp_emissive drive_lamps headlight_pool street_lamp tunnel_lamps light_field_list light_field light_field_sky window_lights reflector reflect_pass street_halo halo_track weather_hooks spray_tint wiper finish_gate_light police_lights police_slot police_look replay_police_look analog_pad rally_gravel rally_gravel_volume dash_mask dash_nose dash_color lamp_flare flare_map shade_fit thunder wet_roll splash rain_bus hush music_kept sound_bank car_bank_shape cockpit_bank stream_header shape_bank race_menu_art rain_roll rain_cars wrong_way snow_roll weather_snow snow_fx snow_remap key_latch track_wall chase_slope data_path data_check terrain_light port_profile live_mode_switch unlock_level variant_switches tournament_variants title_press game_mode_profile exe_image exe_tables_menu exe_tables_config exe_tables_load file_url tach_dim wheel_front rain_spray spray_pace track_light_file track_light_track portal_faces session_rules race_net_wire race_net_drop port_icon_ours race_net_track race_net_reopen track_traits track_registry added_gallery_run showcase_carousel track_guards hud_map_scale added_best_art showcase_tint track_page piece_print replay_prints fam_image fam_spec fam_build car_records car_records_view car_load_assists track_template net_host_no_service net_protocol net_address net_address_saved join_form net_host_list addr_entry addr_box net_host_version shoulder_surface wall_distance drive_96 hud_colours_keep lobby_rules net_tiles net_journey net_texts net_box net_tile_art net_return net_others car_tones warrior_page extras_usage usage_race input_tick_lost race_menu_release link_mode net_setup message_banner hud_cycle card_overlay net_udp_protected net_random net_seal net_seal_peers net_invite input_round_overrun net_fine net_room_wait join_connect join_screen central_invite net_udp_service_key host_port host_screen added_splits pause_map audio_slider music_gain hud_map_clear map_disc helicopter helicopter_sound pursuit car_wheels popup_lamps radar_beep no_tumble median race_list replay_more dash_box_originals sky_behind)
        add_executable(test_${name} tests/test_${name}.c)
        target_link_libraries(test_${name} PRIVATE tnfs_game)
        target_compile_options(test_${name} PRIVATE ${TNFS_WARNINGS})
        add_test(NAME ${name} COMMAND test_${name})
        if(name STREQUAL "track_near")
            set_tests_properties(track_near PROPERTIES TIMEOUT 30)   # a near road that never ends is its failure
        endif()
        if(name STREQUAL "large_file")
            set_tests_properties(large_file PROPERTIES TIMEOUT 120)
        endif()
    endforeach()
    target_sources(test_control_map PRIVATE tests/control_map_steering.c tests/control_map_bindings.c)
    # The network tests on one clock and an in-memory network (tests/support/net_sim.h): the game's network logic without tnfs_net_os, so no system socket,
    # clock or entropy; deterministic for a seed
    add_library(tnfs_net_sim STATIC tests/support/net_sock_mem.c tests/support/net_sim.c)
    target_link_libraries(tnfs_net_sim PUBLIC tnfs_game_logic)
    target_compile_options(tnfs_net_sim PRIVATE ${TNFS_WARNINGS})
    foreach(name net_sim_session net_runtime)
        add_executable(test_${name} tests/test_${name}.c)
        target_link_libraries(test_${name} PRIVATE tnfs_net_sim)
        target_compile_options(test_${name} PRIVATE ${TNFS_WARNINGS})
        add_test(NAME ${name} COMMAND test_${name})
    endforeach()
    # Several machines' link games in one process (tests/support/link_sim.h): the executable's link files themselves, each machine on its own thread with one
    # baton, on the in-memory network's clock
    find_package(Threads REQUIRED)
    add_library(tnfs_link_sim STATIC tests/support/link_sim.c tests/support/link_sim_race.c game/frontend/link_game.c game/frontend/link_session.c game/frontend/link_central.c
        game/frontend/link_messages.c game/frontend/link_race.c)
    target_link_libraries(tnfs_link_sim PUBLIC tnfs_net_sim Threads::Threads)
    target_compile_options(tnfs_link_sim PRIVATE ${TNFS_WARNINGS})
    add_executable(test_net_link_sim tests/test_net_link_sim.c)
    target_link_libraries(test_net_link_sim PRIVATE tnfs_link_sim)
    target_compile_options(test_net_link_sim PRIVATE ${TNFS_WARNINGS})
    add_test(NAME net_link_sim COMMAND test_net_link_sim)
    set_tests_properties(net_link_sim PROPERTIES TIMEOUT 300)
    # every mutable variable it keeps is swapped per machine or shared on purpose (tests/support/link_sim_shared.txt), read from its dead-stripped link
    # map: the variables the link flow reaches. macOS's linker (ld64) only: GNU ld names a static in its map only with -fdata-sections
    # port: both checks below name each static variable; clang on arm64 merges a file's statics into one __MergedGlobals (its GlobalMerge pass) and
    # labels sections ltmpN, so on arm64 they would see neither. What they check is the source's variables, the same on every machine: Linux runs
    # link_node_parts, an Intel Mac both. Off where the target is arm64 (an Apple Silicon Mac, or a universal build), the game's flags untouched.
    set(link_parts_named ON)
    if(CMAKE_C_COMPILER_ID MATCHES "Clang" AND (CMAKE_OSX_ARCHITECTURES MATCHES "arm64"
       OR (NOT CMAKE_OSX_ARCHITECTURES AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm64|aarch64)$")))
        set(link_parts_named OFF)
    endif()
    if(APPLE AND link_parts_named AND NOT CMAKE_C_FLAGS MATCHES "-fsanitize")
        find_package(Python3 COMPONENTS Interpreter)
        if(Python3_FOUND)
            target_link_options(test_net_link_sim PRIVATE -Wl,-dead_strip -Wl,-map,${CMAKE_BINARY_DIR}/test_net_link_sim.map)
            add_test(NAME link_sim_parts COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/link_sim_parts.py ${CMAKE_BINARY_DIR}/test_net_link_sim.map ${CMAKE_SOURCE_DIR})
            set_tests_properties(link_sim_parts PROPERTIES TIMEOUT 60)
        endif()
    endif()
    # the game never links the in-memory network: it would send nothing and say nothing
    foreach(target tnfs tnfs_game tnfs_game_logic)
        get_target_property(links ${target} LINK_LIBRARIES)
        get_target_property(interface_links ${target} INTERFACE_LINK_LIBRARIES)
        foreach(sim tnfs_net_sim tnfs_link_sim)
            if(sim IN_LIST links OR sim IN_LIST interface_links)
                message(FATAL_ERROR "${target} links ${sim}, the tests' in-memory network")
            endif()
        endforeach()
    endforeach()
    # the link layer's mutable variables are those its tables list (game/frontend/link_node.h), in the objects the game links; not under the sanitizers
    if(UNIX AND CMAKE_OBJDUMP AND link_parts_named AND NOT CMAKE_C_FLAGS MATCHES "-fsanitize")
        add_test(NAME link_node_parts COMMAND sh ${CMAKE_SOURCE_DIR}/tests/link_node_parts.sh ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR} ${CMAKE_OBJDUMP})
        set_tests_properties(link_node_parts PROPERTIES TIMEOUT 60)
    endif()
    # the ISO reader on synthetic images (tests/iso_build.c writes them)
    add_executable(test_nfs2 tests/test_nfs2.c tests/iso_build.c)   # NFS II SE cars, on made-up bytes
    target_link_libraries(test_nfs2 PRIVATE tnfs_core)
    target_compile_options(test_nfs2 PRIVATE ${TNFS_WARNINGS})
    add_test(NAME nfs2 COMMAND test_nfs2)
    add_executable(test_nfs2_geo tests/test_nfs2_geo.c)
    target_link_libraries(test_nfs2_geo PRIVATE tnfs_core)
    target_compile_options(test_nfs2_geo PRIVATE ${TNFS_WARNINGS})
    add_test(NAME nfs2_geo COMMAND test_nfs2_geo)
    add_executable(test_nfs2_model tests/test_nfs2_model.c)
    target_link_libraries(test_nfs2_model PRIVATE tnfs_core)
    target_compile_options(test_nfs2_model PRIVATE ${TNFS_WARNINGS})
    add_test(NAME nfs2_model COMMAND test_nfs2_model)
    add_executable(test_nfs2_physics tests/test_nfs2_physics.c)
    target_link_libraries(test_nfs2_physics PRIVATE tnfs_core)
    target_compile_options(test_nfs2_physics PRIVATE ${TNFS_WARNINGS})
    add_test(NAME nfs2_physics COMMAND test_nfs2_physics)
    if(NOT WIN32)   # a sh script
        add_test(NAME studio_nfs2 COMMAND sh ${CMAKE_SOURCE_DIR}/tests/studio_nfs2.sh $<TARGET_FILE:tnfs-studio> $<TARGET_FILE:test_nfs2> $<TARGET_FILE:test_nfs2_model>
                 ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)
        add_test(NAME studio_nfs2_dash COMMAND sh ${CMAKE_SOURCE_DIR}/tests/studio_nfs2_dash.sh $<TARGET_FILE:tnfs-studio> $<TARGET_FILE:test_nfs2> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)
        set_tests_properties(studio_nfs2_dash PROPERTIES TIMEOUT 120)
    endif()
    add_executable(od1_disc tests/od1_disc.c tests/iso_build.c)   # writes the made-up Over Drivin' PS1 disc studio_od1 lists
    target_compile_options(od1_disc PRIVATE ${TNFS_WARNINGS})
    if(NOT WIN32)   # a sh script
        add_test(NAME studio_od1 COMMAND sh ${CMAKE_SOURCE_DIR}/tests/studio_od1.sh $<TARGET_FILE:tnfs-studio> $<TARGET_FILE:od1_disc>)
        set_tests_properties(studio_od1 PROPERTIES TIMEOUT 120)
        add_test(NAME studio_od1_import COMMAND sh ${CMAKE_SOURCE_DIR}/tests/studio_od1_import.sh $<TARGET_FILE:tnfs-studio> $<TARGET_FILE:od1_disc> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)
        set_tests_properties(studio_od1_import PROPERTIES TIMEOUT 120)
        add_test(NAME studio_od1_dash COMMAND sh ${CMAKE_SOURCE_DIR}/tests/studio_od1_dash.sh $<TARGET_FILE:tnfs-studio> $<TARGET_FILE:od1_disc> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)
        set_tests_properties(studio_od1_dash PROPERTIES TIMEOUT 120)
    endif()
    add_executable(test_nfs3 tests/test_nfs3.c tests/iso_build.c)   # NFS III cars, on synthetic bytes
    target_link_libraries(test_nfs3 PRIVATE tnfs_core)
    target_compile_options(test_nfs3 PRIVATE ${TNFS_WARNINGS})
    add_test(NAME nfs3 COMMAND test_nfs3)
    add_test(NAME studio_nfs3_dash COMMAND sh ${CMAKE_SOURCE_DIR}/tests/studio_nfs3_dash.sh $<TARGET_FILE:tnfs-studio> $<TARGET_FILE:test_nfs3> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)
    set_tests_properties(studio_nfs3_dash PROPERTIES TIMEOUT 120)
    add_test(NAME studio_dash_new COMMAND sh ${CMAKE_SOURCE_DIR}/tests/studio_dash_new.sh $<TARGET_FILE:tnfs-studio> $<TARGET_FILE:test_dash_spec> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)
    set_tests_properties(studio_dash_new PROPERTIES TIMEOUT 120)
    add_test(NAME studio_wide_dash COMMAND sh ${CMAKE_SOURCE_DIR}/tests/studio_wide_dash.sh $<TARGET_FILE:tnfs-studio> $<TARGET_FILE:test_wide_dash> $<TARGET_FILE:test_nfs3> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)
    set_tests_properties(studio_wide_dash PROPERTIES TIMEOUT 120)
    add_executable(test_glass_bake tests/test_glass_bake.c)
    target_link_libraries(test_glass_bake PRIVATE tnfs_core)
    target_compile_options(test_glass_bake PRIVATE ${TNFS_WARNINGS})
    add_test(NAME glass_bake COMMAND test_glass_bake)

    add_executable(test_nfs3_model tests/test_nfs3_model.c)
    target_link_libraries(test_nfs3_model PRIVATE tnfs_core)
    target_compile_options(test_nfs3_model PRIVATE ${TNFS_WARNINGS})
    add_test(NAME nfs3_model COMMAND test_nfs3_model)
    add_executable(test_gt2_vol tests/test_gt2_vol.c)
    target_link_libraries(test_gt2_vol PRIVATE tnfs_core)
    target_compile_options(test_gt2_vol PRIVATE ${TNFS_WARNINGS})
    add_test(NAME gt2_vol COMMAND test_gt2_vol)
    add_executable(test_gt2_model tests/test_gt2_model.c)
    target_link_libraries(test_gt2_model PRIVATE tnfs_core)
    target_compile_options(test_gt2_model PRIVATE ${TNFS_WARNINGS})
    add_test(NAME gt2_model COMMAND test_gt2_model)
    add_executable(test_nfs3_fedata tests/test_nfs3_fedata.c)
    target_link_libraries(test_nfs3_fedata PRIVATE tnfs_core)
    target_compile_options(test_nfs3_fedata PRIVATE ${TNFS_WARNINGS})
    add_test(NAME nfs3_fedata COMMAND test_nfs3_fedata)
    add_executable(test_gt2_cars tests/test_gt2_cars.c)
    target_link_libraries(test_gt2_cars PRIVATE tnfs_core)
    target_compile_options(test_gt2_cars PRIVATE ${TNFS_WARNINGS})
    add_test(NAME gt2_cars COMMAND test_gt2_cars)
    add_executable(test_gt2_car_model tests/test_gt2_car_model.c)
    target_link_libraries(test_gt2_car_model PRIVATE tnfs_core)
    target_compile_options(test_gt2_car_model PRIVATE ${TNFS_WARNINGS})
    add_test(NAME gt2_car_model COMMAND test_gt2_car_model)
    add_executable(test_gt2_sound tests/test_gt2_sound.c)
    target_link_libraries(test_gt2_sound PRIVATE tnfs_core)
    target_compile_options(test_gt2_sound PRIVATE ${TNFS_WARNINGS})
    add_test(NAME gt2_sound COMMAND test_gt2_sound)
    add_executable(test_gt2_physics tests/test_gt2_physics.c)
    target_link_libraries(test_gt2_physics PRIVATE tnfs_core)
    target_compile_options(test_gt2_physics PRIVATE ${TNFS_WARNINGS})
    add_test(NAME gt2_physics COMMAND test_gt2_physics)
    add_executable(gt2_disc_write tests/gt2_disc_write.c tests/iso_build.c)   # a made-up GT2 disc for studio_gt2.sh
    target_link_libraries(gt2_disc_write PRIVATE tnfs_core)
    target_compile_options(gt2_disc_write PRIVATE ${TNFS_WARNINGS})
    add_executable(test_car_wheel_art tests/test_car_wheel_art.c)
    target_link_libraries(test_car_wheel_art PRIVATE tnfs_core)
    target_compile_options(test_car_wheel_art PRIVATE ${TNFS_WARNINGS})
    add_test(NAME car_wheel_art COMMAND test_car_wheel_art)
    add_executable(test_car_box tests/test_car_box.c)
    target_link_libraries(test_car_box PRIVATE tnfs_core)
    target_compile_options(test_car_box PRIVATE ${TNFS_WARNINGS})
    add_test(NAME car_box COMMAND test_car_box)

    add_executable(test_car_real_size tests/test_car_real_size.c)
    target_link_libraries(test_car_real_size PRIVATE tnfs_core)
    target_compile_options(test_car_real_size PRIVATE ${TNFS_WARNINGS})
    add_test(NAME car_real_size COMMAND test_car_real_size)

    add_executable(test_nfs3_physics tests/test_nfs3_physics.c)
    target_link_libraries(test_nfs3_physics PRIVATE tnfs_core)
    target_compile_options(test_nfs3_physics PRIVATE ${TNFS_WARNINGS})
    add_test(NAME nfs3_physics COMMAND test_nfs3_physics)
    if(NOT WIN32)   # a sh script
        add_test(NAME studio_gt2 COMMAND sh ${CMAKE_SOURCE_DIR}/tests/studio_gt2.sh $<TARGET_FILE:tnfs-studio> $<TARGET_FILE:gt2_disc_write> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)
        add_test(NAME studio_nfs3 COMMAND sh ${CMAKE_SOURCE_DIR}/tests/studio_nfs3.sh $<TARGET_FILE:tnfs-studio> $<TARGET_FILE:test_nfs3> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)
        add_test(NAME studio_nfs2_track COMMAND sh ${CMAKE_SOURCE_DIR}/tests/studio_nfs2_track.sh $<TARGET_FILE:tnfs> $<TARGET_FILE:tnfs-studio> $<TARGET_FILE:test_nfs2_road> ${CMAKE_SOURCE_DIR}/original)
        set_tests_properties(studio_nfs2_track PROPERTIES SKIP_RETURN_CODE 77)
        add_test(NAME studio_nfs3_track COMMAND sh ${CMAKE_SOURCE_DIR}/tests/studio_nfs3_track.sh $<TARGET_FILE:tnfs> $<TARGET_FILE:tnfs-studio> $<TARGET_FILE:test_nfs3_road> ${CMAKE_SOURCE_DIR}/original)
        set_tests_properties(studio_nfs3_track PROPERTIES SKIP_RETURN_CODE 77)
        add_test(NAME studio_hs_track COMMAND sh ${CMAKE_SOURCE_DIR}/tests/studio_hs_track.sh $<TARGET_FILE:tnfs> $<TARGET_FILE:tnfs-studio> $<TARGET_FILE:test_hs_road> ${CMAKE_SOURCE_DIR}/original)
        set_tests_properties(studio_hs_track PROPERTIES SKIP_RETURN_CODE 77)
    endif()
    add_executable(test_iso9660 tests/test_iso9660.c tests/iso_build.c)
    target_link_libraries(test_iso9660 PRIVATE tnfs_core)
    target_compile_options(test_iso9660 PRIVATE ${TNFS_WARNINGS})
    add_test(NAME iso9660 COMMAND test_iso9660)
    # the update check's curl run without a shell or a window (Windows: CreateProcess), its output read; the test is its own child
    add_executable(test_process_pipe tests/test_process_pipe.c game/platform/sdl3/process_pipe.c)
    target_link_libraries(test_process_pipe PRIVATE tnfs_core)
    target_include_directories(test_process_pipe PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/tests)
    target_compile_options(test_process_pipe PRIVATE ${TNFS_WARNINGS})
    add_test(NAME process_pipe COMMAND test_process_pipe)
    # where the player's data is (game/sys/data_folder.h): the order, a folder that is not there, the lock, a second program
    find_package(SDL3 CONFIG)
    if(SDL3_FOUND)
        add_executable(test_data_folder tests/test_data_folder.c game/platform/sdl3/data_folder.c)
        target_link_libraries(test_data_folder PRIVATE SDL3::SDL3)
        target_include_directories(test_data_folder PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/core)
        target_compile_options(test_data_folder PRIVATE ${TNFS_WARNINGS})
        add_test(NAME data_folder COMMAND test_data_folder)
        add_executable(test_data_move tests/test_data_move.c game/platform/sdl3/data_move.c game/platform/sdl3/data_folder.c)
        target_link_libraries(test_data_move PRIVATE SDL3::SDL3)
        target_include_directories(test_data_move PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/core)
        target_compile_options(test_data_move PRIVATE ${TNFS_WARNINGS})
        add_test(NAME data_move COMMAND test_data_move)
    endif()
    # only a release build reaches our API: the real sender over a fake program, as a development build and as a release one (tests/test_update_send.c)
    find_package(SDL3 CONFIG)
    if(SDL3_FOUND)
        foreach(kind dev release)
            add_executable(test_update_send_${kind} tests/test_update_send.c game/platform/sdl3/update_sdl3.c)
            target_link_libraries(test_update_send_${kind} PRIVATE tnfs_core SDL3::SDL3)
            target_include_directories(test_update_send_${kind} PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/tests)
            target_compile_options(test_update_send_${kind} PRIVATE ${TNFS_WARNINGS})
            add_test(NAME update_send_${kind} COMMAND test_update_send_${kind})
            add_test(NAME update_send_${kind}_off COMMAND test_update_send_${kind} off)
        endforeach()
        target_compile_definitions(test_update_send_release PRIVATE TNFS_RELEASE_BUILD=1)
        # the usage statistics' POST (the same file) against a server of the test's own on 127.0.0.1 (TNFS_USAGE_TEST reaches nothing else)
        foreach(kind dev release)
            add_executable(test_usage_send_${kind} tests/test_usage_send.c game/platform/sdl3/update_sdl3.c)
            target_link_libraries(test_usage_send_${kind} PRIVATE tnfs_core SDL3::SDL3)
            target_include_directories(test_usage_send_${kind} PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/tests)
            target_compile_options(test_usage_send_${kind} PRIVATE ${TNFS_WARNINGS})
            target_compile_definitions(test_usage_send_${kind} PRIVATE TNFS_USAGE_TEST=1)
        endforeach()
        target_compile_definitions(test_usage_send_release PRIVATE TNFS_RELEASE_BUILD=1)
        find_package(Python3 COMPONENTS Interpreter)
        if(Python3_FOUND)
            add_test(NAME usage_send COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/usage_send.py $<TARGET_FILE:test_usage_send_release> $<TARGET_FILE:test_usage_send_dev>)
        endif()
    endif()
    # the Manager's catalogue downloads (launcher/catalogue_get.c): a test build against a server of the test's own on 127.0.0.1, and the release's
    # command line, which knows https and the catalogue only
    if(SDL3_FOUND)
        foreach(kind test release)
            add_executable(test_catalogue_get_${kind} tests/test_catalogue_get.c launcher/catalogue_get.c)
            target_link_libraries(test_catalogue_get_${kind} PRIVATE tnfs_core SDL3::SDL3)
            target_include_directories(test_catalogue_get_${kind} PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/launcher)
            target_compile_options(test_catalogue_get_${kind} PRIVATE ${TNFS_WARNINGS})
        endforeach()
        target_compile_definitions(test_catalogue_get_test PRIVATE TNFS_CATALOGUE_TEST=1)
        add_test(NAME catalogue_get_release COMMAND test_catalogue_get_release)
        find_package(Python3 COMPONENTS Interpreter)
        if(Python3_FOUND)
            add_test(NAME catalogue_get COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/catalogue_get.py $<TARGET_FILE:test_catalogue_get_test>)
        endif()
    endif()
    # tools/udp_delay_proxy.py, the bad network of one machine (tools/link_loopback.sh's NET_PROXY): sockets on 127.0.0.1 alone
    find_package(Python3 COMPONENTS Interpreter)
    if(Python3_FOUND AND NOT WIN32)
        add_test(NAME udp_delay_proxy COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tests/udp_delay_proxy_test.py)
        set_tests_properties(udp_delay_proxy PROPERTIES TIMEOUT 30)
    endif()
    add_test(NAME release_only_sends COMMAND ${CMAKE_COMMAND} -DREPO=${CMAKE_SOURCE_DIR} -P ${CMAKE_SOURCE_DIR}/tests/release_only_sends.cmake)
    # the windowed window kept inside the display's usable area after fullscreen (pure arithmetic)
    add_executable(test_window_fit tests/test_window_fit.c game/platform/window_fit.c)
    target_link_libraries(test_window_fit PRIVATE tnfs_core)
    target_include_directories(test_window_fit PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/tests)
    target_compile_options(test_window_fit PRIVATE ${TNFS_WARNINGS})
    add_test(NAME window_fit COMMAND test_window_fit)
    # the pads' slots when a device comes or goes while the game runs
    add_executable(test_joy_slots tests/test_joy_slots.c game/platform/joy_slots.c)
    target_link_libraries(test_joy_slots PRIVATE tnfs_core)
    target_include_directories(test_joy_slots PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/tests)
    target_compile_options(test_joy_slots PRIVATE ${TNFS_WARNINGS})
    add_test(NAME joy_slots COMMAND test_joy_slots)
    # pad-only play, slice 1: a pad's Race menu binding presses Esc (0x01) as Pause's presses P, through the race's virtual-key path
    add_executable(test_pad_race_menu_key tests/test_pad_race_menu_key.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_pad_race_menu_key PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_pad_race_menu_key PRIVATE m)
    endif()
    target_compile_options(test_pad_race_menu_key PRIVATE ${TNFS_WARNINGS})
    add_test(NAME pad_race_menu_key COMMAND test_pad_race_menu_key)
    # the input script's pad: no PAD press is lost when the game reads its events rarely
    add_executable(test_input_script_pad tests/test_input_script_pad.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_input_script_pad PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_input_script_pad PRIVATE m)
    endif()
    target_compile_options(test_input_script_pad PRIVATE ${TNFS_WARNINGS})
    add_test(NAME input_script_pad COMMAND test_input_script_pad)
    # which pad the game plays with, over SDL's virtual joysticks: a gamepad ahead of a joystick listed first, chosen again when a device comes or goes
    add_executable(test_joy_pick tests/test_joy_pick.c game/viewer/drive_joy.c game/platform/sdl3/platform_joy_sdl3.c game/platform/sdl3/platform_joy_forces_sdl3.c game/platform/joy_slots.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c
                   game/platform/sdl3/input_script.c)
    target_link_libraries(test_joy_pick PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_joy_pick PRIVATE m)
    endif()
    target_compile_options(test_joy_pick PRIVATE ${TNFS_WARNINGS})
    add_test(NAME joy_pick COMMAND test_joy_pick)
    set_tests_properties(joy_pick PROPERTIES TIMEOUT 60)
    # the full-screen key chord (Alt+Enter, Cmd+Ctrl+F): which presses toggle
    add_executable(test_fullscreen_key tests/test_fullscreen_key.c game/platform/fullscreen_key.c)
    target_link_libraries(test_fullscreen_key PRIVATE tnfs_core)
    target_include_directories(test_fullscreen_key PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/tests)
    target_compile_options(test_fullscreen_key PRIVATE ${TNFS_WARNINGS})
    add_test(NAME fullscreen_key COMMAND test_fullscreen_key)
    # the swap interval the renderer's vsync is asked for (when it can pace the game)
    add_executable(test_vsync_plan tests/test_vsync_plan.c game/platform/vsync_plan.c)
    target_link_libraries(test_vsync_plan PRIVATE tnfs_core)
    target_include_directories(test_vsync_plan PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/tests)
    target_compile_options(test_vsync_plan PRIVATE ${TNFS_WARNINGS})
    add_test(NAME vsync_plan COMMAND test_vsync_plan)
    # the frame-time histogram (TNFS_FRAME_STATS=1)
    add_executable(test_frame_stats tests/test_frame_stats.c game/platform/frame_stats.c)
    target_link_libraries(test_frame_stats PRIVATE tnfs_core)
    target_include_directories(test_frame_stats PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/tests)
    target_compile_options(test_frame_stats PRIVATE ${TNFS_WARNINGS})
    add_test(NAME frame_stats COMMAND test_frame_stats)
    add_executable(test_priority_policy tests/test_priority_policy.c game/platform/priority_policy.c)
    target_link_libraries(test_priority_policy PRIVATE tnfs_core)
    target_include_directories(test_priority_policy PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/tests)
    target_compile_options(test_priority_policy PRIVATE ${TNFS_WARNINGS})
    add_test(NAME priority_policy COMMAND test_priority_policy)
    # the CD check of the clean configuration background runs when original/ is there
    target_compile_definitions(test_config_bgnd PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_gallery_layout PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_gallery_setup PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_lunar_speech PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_lunar_art PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_stock_content PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_lunar_card PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_hud_map_scale PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_car_piece PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_mesh_layout PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_mesh_build PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_car_scene PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_shpi_build PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_shpi_flat PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_car_kit PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_car_resize PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_car_texture_add PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_cfm_build PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_mod_check PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_car_import_layout PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_obj_read PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_car_steer PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_car_check_wheels PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_car_import PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_car_kit_banks PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_car_paint_cfm PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_car_black_paint PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_sources(test_controls_plus PRIVATE tests/controls_plus_fake.c tests/controls_plus_tuning.c tests/controls_plus_drawing.c tests/controls_plus_keyboard.c tests/controls_plus_help.c)
    target_compile_options(test_controls_plus PRIVATE -fno-inline)   # its many tests' Runs, inlined into main, overflow the stack under a sanitizer
    target_compile_definitions(test_car_flat_paint PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_car_livery_unlamp PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_car_mask_class PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_car_mask_files PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_car_pipes PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_rain_roll PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_snow_roll PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_helicopter_sound PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_police_radio PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_drive_lamps PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_car_bank_shape PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_car_colours PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_car_paint_dash PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_dash_box_originals PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    set_tests_properties(dash_box_originals PROPERTIES SKIP_RETURN_CODE 77)
    target_compile_definitions(test_title_art PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_item_art PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_port_icon_ours PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_executable(test_net_loss_count tests/test_net_loss_count.c game/frontend/link_messages.c)   # the executable's file, its transport stubbed by the test
    target_link_libraries(test_net_loss_count PRIVATE tnfs_game)
    target_compile_options(test_net_loss_count PRIVATE ${TNFS_WARNINGS})
    add_test(NAME net_loss_count COMMAND test_net_loss_count)
    add_executable(test_net_join_retry tests/test_net_join_retry.c game/frontend/link_session.c)   # the executable's file, its screen calls stubbed by the test
    target_link_libraries(test_net_join_retry PRIVATE tnfs_game)
    target_compile_options(test_net_join_retry PRIVATE ${TNFS_WARNINGS})
    add_test(NAME net_join_retry COMMAND test_net_join_retry)
    add_executable(test_link_reopen tests/test_link_reopen.c game/frontend/link_session.c)   # the host's game opening again after a race: the executable's file, its entries' calls recorded by the test
    target_link_libraries(test_link_reopen PRIVATE tnfs_game)
    target_compile_options(test_link_reopen PRIVATE ${TNFS_WARNINGS})
    add_test(NAME link_reopen COMMAND test_link_reopen)
    target_sources(test_data_check PRIVATE tests/iso_build.c)   # the synthetic images of the ISO checks
    target_sources(test_port_settings_session PRIVATE game/frontend/link_rules.c tests/link_rules_stubs.c)   # the rules a host composes (the executable's file)
    target_compile_definitions(test_data_check PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_exe_image PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_exe_tables_menu PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_exe_tables_config PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_definitions(test_exe_tables_load PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_include_directories(test_exe_tables_load PRIVATE tests)
    target_include_directories(test_exe_tables_menu PRIVATE tests)
    target_include_directories(test_exe_tables_config PRIVATE tests)
    # the exe-table extractors (game/exe/exe_tables_<family>.c): each against the table the port still holds
    foreach(name exe_tables_ai exe_tables_split exe_tables_view exe_tables_track)
        add_executable(test_${name} tests/test_${name}.c)
        target_link_libraries(test_${name} PRIVATE tnfs_game)
        target_compile_options(test_${name} PRIVATE ${TNFS_WARNINGS})
        target_compile_definitions(test_${name} PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
        add_test(NAME ${name} COMMAND test_${name})
    endforeach()
    # port: the mirror kept on the dash (drive_mirror.c, the viewer's: built into the test with its source)
    add_executable(test_mirror_on_dash tests/test_mirror_on_dash.c game/viewer/drive_mirror.c game/viewer/follow_arm.c game/viewer/follow_behind.c game/viewer/modern_road.c
                   game/sys/bands.c game/sys/band_index.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_include_directories(test_mirror_on_dash PRIVATE game)
    target_link_libraries(test_mirror_on_dash PRIVATE tnfs_game SDL3::SDL3)
    target_compile_options(test_mirror_on_dash PRIVATE ${TNFS_WARNINGS})
    add_test(NAME mirror_on_dash COMMAND test_mirror_on_dash)
    # the screen picture's pool across races (ea_lib's pictures, built into the test with its source)
    add_executable(test_screen_pool tests/test_screen_pool.c game/frontend/ea_lib.c)
    target_link_libraries(test_screen_pool PRIVATE tnfs_game)
    target_compile_options(test_screen_pool PRIVATE ${TNFS_WARNINGS})
    add_test(NAME screen_pool COMMAND test_screen_pool)
    # the menus' banks: a mod's refused, a missing palette made (ea_lib built into the test with its source)
    add_executable(test_menu_banks tests/test_menu_banks.c game/frontend/ea_lib.c)
    target_link_libraries(test_menu_banks PRIVATE tnfs_game)
    target_compile_options(test_menu_banks PRIVATE ${TNFS_WARNINGS})
    add_test(NAME menu_banks COMMAND test_menu_banks)
    # port (render scale): the scaled viewport, built into the test with its source
    add_executable(test_render_scale tests/test_render_scale.c game/viewer/ported_viewport.c)
    target_include_directories(test_render_scale PRIVATE game)
    target_link_libraries(test_render_scale PRIVATE tnfs_game)
    target_compile_options(test_render_scale PRIVATE ${TNFS_WARNINGS})
    add_test(NAME render_scale COMMAND test_render_scale)
    # port: the tunnel lamps' module, built into the test with its source
    add_executable(test_view_lamps tests/test_view_lamps.c game/viewer/view_lamps.c)
    target_include_directories(test_view_lamps PRIVATE game)
    target_link_libraries(test_view_lamps PRIVATE tnfs_game)
    target_compile_options(test_view_lamps PRIVATE ${TNFS_WARNINGS})
    add_test(NAME view_lamps COMMAND test_view_lamps)
    add_executable(test_view_pick tests/test_view_pick.c game/viewer/view_pick.c)
    target_include_directories(test_view_pick PRIVATE game)
    target_link_libraries(test_view_pick PRIVATE tnfs_game)
    target_compile_options(test_view_pick PRIVATE ${TNFS_WARNINGS})
    add_test(NAME view_pick COMMAND test_view_pick)
    add_executable(test_class_overlay tests/test_class_overlay.c)
    target_include_directories(test_class_overlay PRIVATE game)
    target_link_libraries(test_class_overlay PRIVATE tnfs_game)
    target_compile_options(test_class_overlay PRIVATE ${TNFS_WARNINGS})
    add_test(NAME class_overlay COMMAND test_class_overlay)
    add_executable(test_drive_light_edit_text tests/test_drive_light_edit_text.c game/viewer/drive_light_edit_text.c)   # the light editor's words over the race
    target_include_directories(test_drive_light_edit_text PRIVATE tests ${CMAKE_SOURCE_DIR})
    target_compile_options(test_drive_light_edit_text PRIVATE ${TNFS_WARNINGS})
    add_test(NAME drive_light_edit_text COMMAND test_drive_light_edit_text)
    add_test(NAME light_files_marked COMMAND sh ${CMAKE_SOURCE_DIR}/tests/light_files_marked.sh ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/light_files_marked)
    add_executable(test_drive_light_mouth tests/test_drive_light_mouth.c)
    target_include_directories(test_drive_light_mouth PRIVATE game tests)
    target_link_libraries(test_drive_light_mouth PRIVATE tnfs_game)
    target_compile_options(test_drive_light_mouth PRIVATE ${TNFS_WARNINGS})
    add_test(NAME drive_light_mouth COMMAND test_drive_light_mouth)
    add_executable(test_class_cache tests/test_class_cache.c)
    target_include_directories(test_class_cache PRIVATE game)
    target_link_libraries(test_class_cache PRIVATE tnfs_game)
    target_compile_options(test_class_cache PRIVATE ${TNFS_WARNINGS})
    add_test(NAME class_cache COMMAND test_class_cache)
    add_executable(test_dial_ellipse tests/test_dial_ellipse.c)
    target_include_directories(test_dial_ellipse PRIVATE game)
    target_compile_options(test_dial_ellipse PRIVATE ${TNFS_WARNINGS})
    add_test(NAME dial_ellipse COMMAND test_dial_ellipse)
    add_executable(test_modern_road tests/test_modern_road.c game/viewer/modern_road.c)
    target_include_directories(test_modern_road PRIVATE game)
    target_link_libraries(test_modern_road PRIVATE tnfs_game)
    target_compile_options(test_modern_road PRIVATE ${TNFS_WARNINGS})
    add_test(NAME modern_road COMMAND test_modern_road)
    add_executable(test_cone_cells tests/test_cone_cells.c game/viewer/cone_cells.c game/viewer/modern_road.c)
    target_include_directories(test_cone_cells PRIVATE game)
    target_link_libraries(test_cone_cells PRIVATE tnfs_game)
    target_compile_options(test_cone_cells PRIVATE ${TNFS_WARNINGS})
    add_test(NAME cone_cells COMMAND test_cone_cells)
    add_executable(test_tunnel_cells tests/test_tunnel_cells.c game/viewer/tunnel_cells.c)
    target_include_directories(test_tunnel_cells PRIVATE game)
    target_link_libraries(test_tunnel_cells PRIVATE tnfs_game)
    target_compile_options(test_tunnel_cells PRIVATE ${TNFS_WARNINGS})
    add_test(NAME tunnel_cells COMMAND test_tunnel_cells)
    add_executable(test_weather_draw tests/test_weather_draw.c game/viewer/weather_draw.c)
    target_include_directories(test_weather_draw PRIVATE game)
    target_link_libraries(test_weather_draw PRIVATE tnfs_game)
    target_compile_options(test_weather_draw PRIVATE ${TNFS_WARNINGS})
    add_test(NAME weather_draw COMMAND test_weather_draw)
    add_executable(test_wiper_draw tests/test_wiper_draw.c game/viewer/wiper_draw.c)
    target_include_directories(test_wiper_draw PRIVATE game)
    target_link_libraries(test_wiper_draw PRIVATE tnfs_game)
    target_compile_options(test_wiper_draw PRIVATE ${TNFS_WARNINGS})
    add_test(NAME wiper_draw COMMAND test_wiper_draw)
    add_executable(test_wiper_points tests/test_wiper_points.c)
    target_link_libraries(test_wiper_points PRIVATE tnfs_core)
    target_compile_options(test_wiper_points PRIVATE ${TNFS_WARNINGS})
    add_test(NAME wiper_points COMMAND test_wiper_points)
    add_executable(test_wiper_art tests/test_wiper_art.c game/viewer/wiper_art.c game/race/wiper.c)   # the wiper made of the car's drawings
    target_include_directories(test_wiper_art PRIVATE game)
    target_link_libraries(test_wiper_art PRIVATE tnfs_game)
    target_compile_options(test_wiper_art PRIVATE ${TNFS_WARNINGS})
    add_test(NAME wiper_art COMMAND test_wiper_art)
    add_executable(test_wiper_scene tests/test_wiper_scene.c game/viewer/wiper_scene.c)
    target_include_directories(test_wiper_scene PRIVATE game)
    target_link_libraries(test_wiper_scene PRIVATE tnfs_game)
    target_compile_options(test_wiper_scene PRIVATE ${TNFS_WARNINGS})
    add_test(NAME wiper_scene COMMAND test_wiper_scene)
    add_executable(test_ppm_write tests/test_ppm_write.c game/viewer/ppm_write.c)
    target_include_directories(test_ppm_write PRIVATE game)
    target_link_libraries(test_ppm_write PRIVATE tnfs_game)
    target_compile_options(test_ppm_write PRIVATE ${TNFS_WARNINGS})
    add_test(NAME ppm_write COMMAND test_ppm_write)
    add_executable(test_spray_v4 tests/test_spray_v4.c game/race/spray_v4.c game/viewer/spray_v4_art.c)
    target_include_directories(test_spray_v4 PRIVATE game)
    target_link_libraries(test_spray_v4 PRIVATE tnfs_game)
    target_compile_options(test_spray_v4 PRIVATE ${TNFS_WARNINGS})
    add_test(NAME spray_v4 COMMAND test_spray_v4)
    add_executable(test_vapour_car tests/test_vapour_car.c game/race/vapour_car.c)
    target_include_directories(test_vapour_car PRIVATE game)
    target_link_libraries(test_vapour_car PRIVATE tnfs_game)
    target_compile_options(test_vapour_car PRIVATE ${TNFS_WARNINGS})
    add_test(NAME vapour_car COMMAND test_vapour_car)
    add_executable(test_sparks tests/test_sparks.c game/race/sparks.c game/race/sparks_race.c)
    target_include_directories(test_sparks PRIVATE game)
    target_link_libraries(test_sparks PRIVATE tnfs_game)
    target_compile_options(test_sparks PRIVATE ${TNFS_WARNINGS})
    add_test(NAME sparks COMMAND test_sparks)
    add_executable(test_roadblock_draw tests/test_roadblock_draw.c game/viewer/roadblock_draw.c)
    target_include_directories(test_roadblock_draw PRIVATE game)
    target_link_libraries(test_roadblock_draw PRIVATE tnfs_game)
    target_compile_options(test_roadblock_draw PRIVATE ${TNFS_WARNINGS})
    add_test(NAME roadblock_draw COMMAND test_roadblock_draw)
    add_executable(test_helicopter_draw tests/test_helicopter_draw.c game/viewer/helicopter_draw.c)
    target_include_directories(test_helicopter_draw PRIVATE game)
    target_link_libraries(test_helicopter_draw PRIVATE tnfs_game)
    target_compile_options(test_helicopter_draw PRIVATE ${TNFS_WARNINGS})
    add_test(NAME helicopter_draw COMMAND test_helicopter_draw)
    add_executable(test_sparks_draw tests/test_sparks_draw.c game/viewer/sparks_draw.c game/race/sparks.c)
    target_include_directories(test_sparks_draw PRIVATE game)
    target_link_libraries(test_sparks_draw PRIVATE tnfs_game)
    target_compile_options(test_sparks_draw PRIVATE ${TNFS_WARNINGS})
    add_test(NAME sparks_draw COMMAND test_sparks_draw)
    add_executable(test_spray_v4_tables tests/test_spray_v4_tables.c game/viewer/spray_v4_draw.c game/viewer/spray_v4_art.c game/race/spray_v4.c)
    target_include_directories(test_spray_v4_tables PRIVATE game)
    target_link_libraries(test_spray_v4_tables PRIVATE tnfs_game)
    target_compile_options(test_spray_v4_tables PRIVATE ${TNFS_WARNINGS})
    add_test(NAME spray_v4_tables COMMAND test_spray_v4_tables)
    add_executable(test_wet_zones tests/test_wet_zones.c)
    target_include_directories(test_wet_zones PRIVATE game)
    target_link_libraries(test_wet_zones PRIVATE tnfs_game)
    target_compile_options(test_wet_zones PRIVATE ${TNFS_WARNINGS})
    add_test(NAME wet_zones COMMAND test_wet_zones)
    # port (emissive lamps): no tint, light table or fog table moves an emissive palette entry
    add_executable(test_palette_emissive tests/test_palette_emissive.c game/viewer/modern_road.c)
    target_include_directories(test_palette_emissive PRIVATE game)
    target_link_libraries(test_palette_emissive PRIVATE tnfs_game)
    target_compile_options(test_palette_emissive PRIVATE ${TNFS_WARNINGS})
    add_test(NAME palette_emissive COMMAND test_palette_emissive)
    add_executable(test_table_rows tests/test_table_rows.c game/viewer/modern_road.c)
    target_include_directories(test_table_rows PRIVATE game)
    target_link_libraries(test_table_rows PRIVATE tnfs_game)
    target_compile_options(test_table_rows PRIVATE ${TNFS_WARNINGS})
    add_test(NAME table_rows COMMAND test_table_rows)
    # port: the light and fog tables' nearest-colour search equals a plain search of every usable colour
    add_executable(test_shade_shown tests/test_shade_shown.c game/viewer/shade_shown.c game/viewer/modern_road.c)
    target_include_directories(test_shade_shown PRIVATE game)
    target_link_libraries(test_shade_shown PRIVATE tnfs_game)
    target_compile_options(test_shade_shown PRIVATE ${TNFS_WARNINGS})
    add_test(NAME shade_shown COMMAND test_shade_shown)
    add_executable(test_table_search tests/test_table_search.c game/viewer/modern_road.c)
    target_include_directories(test_table_search PRIVATE game)
    target_link_libraries(test_table_search PRIVATE tnfs_game)
    target_compile_options(test_table_search PRIVATE ${TNFS_WARNINGS})
    add_test(NAME table_search COMMAND test_table_search)
    add_executable(test_weather_rows tests/test_weather_rows.c game/viewer/weather_draw.c game/viewer/weather_sky.c game/viewer/modern_road.c game/viewer/modern_look.c game/platform/frame_stats.c)
    target_include_directories(test_weather_rows PRIVATE game)
    target_link_libraries(test_weather_rows PRIVATE tnfs_game)
    target_compile_options(test_weather_rows PRIVATE ${TNFS_WARNINGS})
    add_test(NAME weather_rows COMMAND test_weather_rows)
    # port: the render bands' exactness (a clipped draw equals the unclipped one inside the clip): the viewer's rasterizers built in
    add_executable(test_band_exact tests/test_band_exact.c game/viewer/modern_road.c game/viewer/sky_smooth.c game/viewer/horizon_smooth.c game/sys/band_index.c game/platform/frame_stats.c)
    target_include_directories(test_band_exact PRIVATE game)
    target_link_libraries(test_band_exact PRIVATE tnfs_game)
    target_compile_options(test_band_exact PRIVATE ${TNFS_WARNINGS})
    add_test(NAME band_exact COMMAND test_band_exact)
    add_executable(test_modern_style tests/test_modern_style.c game/viewer/modern_road.c)
    target_include_directories(test_modern_style PRIVATE game)
    target_link_libraries(test_modern_style PRIVATE tnfs_game)
    target_compile_options(test_modern_style PRIVATE ${TNFS_WARNINGS})
    add_test(NAME modern_style COMMAND test_modern_style)
    add_executable(test_modern_look tests/test_modern_look.c game/viewer/modern_look.c game/viewer/modern_road.c game/race/weather.c)
    target_include_directories(test_modern_look PRIVATE game)
    target_link_libraries(test_modern_look PRIVATE tnfs_game)
    target_compile_options(test_modern_look PRIVATE ${TNFS_WARNINGS})
    add_test(NAME modern_look COMMAND test_modern_look)
    add_executable(test_lamp_entries tests/test_lamp_entries.c game/viewer/modern_road.c game/viewer/horizon_smooth.c game/sys/band_index.c game/platform/frame_stats.c)
    target_include_directories(test_lamp_entries PRIVATE game)
    target_link_libraries(test_lamp_entries PRIVATE tnfs_game)
    target_compile_options(test_lamp_entries PRIVATE ${TNFS_WARNINGS})
    add_test(NAME lamp_entries COMMAND test_lamp_entries)
    add_executable(test_horizon_smooth tests/test_horizon_smooth.c game/viewer/horizon_smooth.c game/sys/band_index.c game/platform/frame_stats.c)
    target_include_directories(test_horizon_smooth PRIVATE game)
    target_link_libraries(test_horizon_smooth PRIVATE tnfs_game)
    target_compile_options(test_horizon_smooth PRIVATE ${TNFS_WARNINGS})
    add_test(NAME horizon_smooth COMMAND test_horizon_smooth)
    add_executable(test_sky_art_draw tests/test_sky_art_draw.c game/viewer/sky_art_draw.c game/viewer/horizon_smooth.c game/sys/band_index.c game/platform/frame_stats.c)
    target_include_directories(test_sky_art_draw PRIVATE game)
    target_link_libraries(test_sky_art_draw PRIVATE tnfs_game)
    target_compile_options(test_sky_art_draw PRIVATE ${TNFS_WARNINGS})
    add_test(NAME sky_art_draw COMMAND test_sky_art_draw)
    add_executable(test_gen_sky tests/test_gen_sky.c game/viewer/gen_sky.c game/viewer/gen_sky_mood.c)
    target_include_directories(test_gen_sky PRIVATE game)
    target_link_libraries(test_gen_sky PRIVATE tnfs_game)
    target_compile_options(test_gen_sky PRIVATE ${TNFS_WARNINGS})
    add_test(NAME gen_sky COMMAND test_gen_sky)
    add_executable(test_sky_tilt tests/test_sky_tilt.c game/viewer/sky_tilt.c)
    target_include_directories(test_sky_tilt PRIVATE game)
    target_link_libraries(test_sky_tilt PRIVATE tnfs_game)
    target_compile_options(test_sky_tilt PRIVATE ${TNFS_WARNINGS})
    add_test(NAME sky_tilt COMMAND test_sky_tilt)
    add_executable(test_sky_smooth tests/test_sky_smooth.c game/viewer/sky_smooth.c game/viewer/horizon_smooth.c game/sys/band_index.c game/platform/frame_stats.c)
    target_include_directories(test_sky_smooth PRIVATE game)
    target_link_libraries(test_sky_smooth PRIVATE tnfs_game)
    target_compile_options(test_sky_smooth PRIVATE ${TNFS_WARNINGS})
    add_test(NAME sky_smooth COMMAND test_sky_smooth)
    add_executable(test_drive_bumper tests/test_drive_bumper.c game/viewer/drive_bumper.c game/gfx/blit.c)
    target_include_directories(test_drive_bumper PRIVATE game)
    target_link_libraries(test_drive_bumper PRIVATE tnfs_game)
    target_compile_options(test_drive_bumper PRIVATE ${TNFS_WARNINGS})
    add_test(NAME drive_bumper COMMAND test_drive_bumper)
    add_executable(test_sun_flare tests/test_sun_flare.c game/viewer/sun_flare.c)
    target_include_directories(test_sun_flare PRIVATE game)
    target_link_libraries(test_sun_flare PRIVATE tnfs_game)
    target_compile_options(test_sun_flare PRIVATE ${TNFS_WARNINGS})
    add_test(NAME sun_flare COMMAND test_sun_flare)

    add_executable(test_car_render_sides tests/test_car_render_sides.c)
    target_include_directories(test_car_render_sides PRIVATE game)
    target_link_libraries(test_car_render_sides PRIVATE tnfs_game)
    target_compile_options(test_car_render_sides PRIVATE ${TNFS_WARNINGS})
    add_test(NAME car_render_sides COMMAND test_car_render_sides)
    add_executable(test_shine_draw tests/test_shine_draw.c)
    target_include_directories(test_shine_draw PRIVATE game)
    target_link_libraries(test_shine_draw PRIVATE tnfs_game)
    target_compile_options(test_shine_draw PRIVATE ${TNFS_WARNINGS})
    add_test(NAME shine_draw COMMAND test_shine_draw)
    add_executable(test_shine_class tests/test_shine_class.c)
    target_include_directories(test_shine_class PRIVATE game)
    target_link_libraries(test_shine_class PRIVATE tnfs_game)
    target_compile_options(test_shine_class PRIVATE ${TNFS_WARNINGS})
    add_test(NAME shine_class COMMAND test_shine_class)
    add_executable(test_sink_shine tests/test_sink_shine.c game/viewer/object_sink.c game/viewer/modern_road.c)
    target_include_directories(test_sink_shine PRIVATE game)
    target_link_libraries(test_sink_shine PRIVATE tnfs_game)
    target_compile_options(test_sink_shine PRIVATE ${TNFS_WARNINGS})
    add_test(NAME sink_shine COMMAND test_sink_shine)
    add_executable(test_body_shine tests/test_body_shine.c game/viewer/body_shine.c game/viewer/object_sink.c game/viewer/modern_road.c)
    target_include_directories(test_body_shine PRIVATE game)
    target_link_libraries(test_body_shine PRIVATE tnfs_game)
    target_compile_options(test_body_shine PRIVATE ${TNFS_WARNINGS})
    add_test(NAME body_shine COMMAND test_body_shine)
    add_executable(test_modern_objects tests/test_modern_objects.c game/viewer/object_sink.c game/viewer/modern_road.c)
    target_include_directories(test_modern_objects PRIVATE game)
    target_link_libraries(test_modern_objects PRIVATE tnfs_game)
    target_compile_options(test_modern_objects PRIVATE ${TNFS_WARNINGS})
    add_test(NAME modern_objects COMMAND test_modern_objects)
    add_executable(test_close_boxes tests/test_close_boxes.c)
    target_include_directories(test_close_boxes PRIVATE game)
    target_link_libraries(test_close_boxes PRIVATE tnfs_game)
    target_compile_options(test_close_boxes PRIVATE ${TNFS_WARNINGS})
    add_test(NAME close_boxes COMMAND test_close_boxes)
    add_executable(test_near_scenery tests/test_near_scenery.c)
    target_include_directories(test_near_scenery PRIVATE game)
    target_link_libraries(test_near_scenery PRIVATE tnfs_game)
    target_compile_options(test_near_scenery PRIVATE ${TNFS_WARNINGS})
    add_test(NAME near_scenery COMMAND test_near_scenery)
    add_executable(test_object_sink tests/test_object_sink.c game/viewer/object_sink.c game/viewer/modern_road.c)
    target_include_directories(test_object_sink PRIVATE game)
    target_link_libraries(test_object_sink PRIVATE tnfs_game)
    target_compile_options(test_object_sink PRIVATE ${TNFS_WARNINGS})
    add_test(NAME object_sink COMMAND test_object_sink)
    add_executable(test_layer_compose tests/test_layer_compose.c game/viewer/layer_compose.c)
    target_include_directories(test_layer_compose PRIVATE game)
    target_link_libraries(test_layer_compose PRIVATE tnfs_game)
    target_compile_options(test_layer_compose PRIVATE ${TNFS_WARNINGS})
    add_test(NAME layer_compose COMMAND test_layer_compose)

    add_executable(test_dash_wide tests/test_dash_wide.c game/viewer/dash_wide.c)
    target_include_directories(test_dash_wide PRIVATE game .)
    target_link_libraries(test_dash_wide PRIVATE tnfs_game)
    target_compile_options(test_dash_wide PRIVATE ${TNFS_WARNINGS})
    add_test(NAME dash_wide COMMAND test_dash_wide)
    add_executable(test_door_mirror tests/test_door_mirror.c game/viewer/door_mirror.c)
    target_include_directories(test_door_mirror PRIVATE game .)
    target_link_libraries(test_door_mirror PRIVATE tnfs_game)
    target_compile_options(test_door_mirror PRIVATE ${TNFS_WARNINGS})
    add_test(NAME door_mirror_off_4_3 COMMAND test_door_mirror)

    add_executable(test_central_opponent tests/test_central_opponent.c)
    target_include_directories(test_central_opponent PRIVATE game .)
    target_link_libraries(test_central_opponent PRIVATE tnfs_game)
    target_compile_options(test_central_opponent PRIVATE ${TNFS_WARNINGS})
    add_test(NAME central_opponent COMMAND test_central_opponent)
    add_executable(test_central_warrior_keep tests/test_central_warrior_keep.c)
    target_include_directories(test_central_warrior_keep PRIVATE game .)
    target_link_libraries(test_central_warrior_keep PRIVATE tnfs_game)
    target_compile_options(test_central_warrior_keep PRIVATE ${TNFS_WARNINGS})
    add_test(NAME central_warrior_keep COMMAND test_central_warrior_keep)
    add_executable(test_central_rival_card tests/test_central_rival_card.c)
    target_include_directories(test_central_rival_card PRIVATE game .)
    target_link_libraries(test_central_rival_card PRIVATE tnfs_game)
    target_compile_options(test_central_rival_card PRIVATE ${TNFS_WARNINGS})
    add_test(NAME central_rival_card COMMAND test_central_rival_card)
    add_executable(test_central_leave tests/test_central_leave.c)
    target_include_directories(test_central_leave PRIVATE game .)
    target_link_libraries(test_central_leave PRIVATE tnfs_game)
    target_compile_options(test_central_leave PRIVATE ${TNFS_WARNINGS})
    add_test(NAME central_leave COMMAND test_central_leave)
    add_executable(test_central_intro_key tests/test_central_intro_key.c)
    target_include_directories(test_central_intro_key PRIVATE game .)
    target_link_libraries(test_central_intro_key PRIVATE tnfs_game)
    target_compile_options(test_central_intro_key PRIVATE ${TNFS_WARNINGS})
    add_test(NAME central_intro_key COMMAND test_central_intro_key)
    add_executable(test_central_banner tests/test_central_banner.c)
    target_include_directories(test_central_banner PRIVATE game .)
    target_link_libraries(test_central_banner PRIVATE tnfs_game)
    target_compile_options(test_central_banner PRIVATE ${TNFS_WARNINGS})
    add_test(NAME central_banner COMMAND test_central_banner)
    add_executable(test_boot_screen tests/test_boot_screen.c)
    target_include_directories(test_boot_screen PRIVATE game .)
    target_link_libraries(test_boot_screen PRIVATE tnfs_game)
    target_compile_options(test_boot_screen PRIVATE ${TNFS_WARNINGS})
    add_test(NAME boot_screen COMMAND test_boot_screen)

    foreach(t boot_relief_ops boot_relief boot_quant art_cache screen_hold car_light_cache)
        add_executable(test_${t} tests/test_${t}.c)
        target_include_directories(test_${t} PRIVATE game .)
        target_link_libraries(test_${t} PRIVATE tnfs_game)
        target_compile_options(test_${t} PRIVATE ${TNFS_WARNINGS})
        add_test(NAME ${t} COMMAND test_${t})
    endforeach()
    add_executable(test_credits tests/test_credits.c)
    target_include_directories(test_credits PRIVATE game .)
    target_link_libraries(test_credits PRIVATE tnfs_game)
    target_compile_options(test_credits PRIVATE ${TNFS_WARNINGS})
    add_test(NAME credits COMMAND test_credits)
    add_executable(test_credits_pages tests/test_credits_pages.c)
    target_include_directories(test_credits_pages PRIVATE game .)
    target_link_libraries(test_credits_pages PRIVATE tnfs_game)
    target_compile_options(test_credits_pages PRIVATE ${TNFS_WARNINGS})
    add_test(NAME credits_pages COMMAND test_credits_pages)
    add_executable(test_credits_relief tests/test_credits_relief.c)
    target_include_directories(test_credits_relief PRIVATE game .)
    target_link_libraries(test_credits_relief PRIVATE tnfs_game)
    target_compile_options(test_credits_relief PRIVATE ${TNFS_WARNINGS})
    add_test(NAME credits_relief COMMAND test_credits_relief)
    add_executable(test_version_footer tests/test_version_footer.c)
    target_include_directories(test_version_footer PRIVATE game .)
    target_link_libraries(test_version_footer PRIVATE tnfs_game)
    target_compile_options(test_version_footer PRIVATE ${TNFS_WARNINGS})
    add_test(NAME version_footer COMMAND test_version_footer)
    add_executable(test_port_stats tests/test_port_stats.c)
    target_include_directories(test_port_stats PRIVATE game .)
    target_link_libraries(test_port_stats PRIVATE tnfs_game)
    target_compile_options(test_port_stats PRIVATE ${TNFS_WARNINGS})
    add_test(NAME port_stats COMMAND test_port_stats)
    add_executable(test_port_usage tests/test_port_usage.c)
    target_include_directories(test_port_usage PRIVATE game .)
    target_link_libraries(test_port_usage PRIVATE tnfs_game)
    target_compile_options(test_port_usage PRIVATE ${TNFS_WARNINGS})
    add_test(NAME port_usage COMMAND test_port_usage)
    add_executable(test_first_run_flow tests/test_first_run_flow.c game/sys/first_run_flow.c)   # the first start's counting, with stand-ins for the counters
    target_include_directories(test_first_run_flow PRIVATE game . core)
    target_compile_options(test_first_run_flow PRIVATE ${TNFS_WARNINGS})
    add_test(NAME first_run_flow COMMAND test_first_run_flow)
    add_executable(test_manager_start tests/test_manager_start.c game/sys/manager_start.c)   # when the game opens the Manager, and which program
    target_include_directories(test_manager_start PRIVATE . tests)
    target_compile_options(test_manager_start PRIVATE ${TNFS_WARNINGS})
    add_test(NAME manager_start COMMAND test_manager_start)
    add_test(NAME manager_start_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/manager_start.sh $<TARGET_FILE:tnfs> $<TARGET_FILE:test_data_folder>)
    set_tests_properties(manager_start_game PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)
    add_executable(test_setup_copy tests/test_setup_copy.c launcher/setup_copy.c game/sys/first_run_flow.c)   # a first start through the Manager, the same way
    target_include_directories(test_setup_copy PRIVATE game . core)
    target_compile_options(test_setup_copy PRIVATE ${TNFS_WARNINGS})
    add_test(NAME setup_copy COMMAND test_setup_copy)
    add_executable(test_highlight_sound tests/test_highlight_sound.c launcher/highlight_sound.c core/formats/bnk.c)   # the Manager's highlight sound, from a bank the test makes
    target_include_directories(test_highlight_sound PRIVATE . core tests)
    target_compile_options(test_highlight_sound PRIVATE ${TNFS_WARNINGS})
    target_link_libraries(test_highlight_sound PRIVATE SDL3::SDL3)
    file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/highlight_sound_cd/SIMDATA)
    add_test(NAME highlight_sound COMMAND test_highlight_sound ${CMAKE_BINARY_DIR}/highlight_sound_cd)

    if(NOT WIN32)   # the AppImage's menu entries: Linux files (the macOS run checks the same code)
        add_executable(test_appimage_menu tests/test_appimage_menu.c game/sys/appimage_menu.c)
        target_include_directories(test_appimage_menu PRIVATE game .)
        target_compile_options(test_appimage_menu PRIVATE ${TNFS_WARNINGS})
        add_test(NAME appimage_menu COMMAND test_appimage_menu)
    endif()
    add_executable(test_cheat_switches tests/test_cheat_switches.c)
    target_include_directories(test_cheat_switches PRIVATE game .)
    target_link_libraries(test_cheat_switches PRIVATE tnfs_game)
    target_compile_options(test_cheat_switches PRIVATE ${TNFS_WARNINGS})
    add_test(NAME cheat_switches COMMAND test_cheat_switches)
    add_executable(test_game_list_edition tests/test_game_list_edition.c)
    target_include_directories(test_game_list_edition PRIVATE game .)
    target_link_libraries(test_game_list_edition PRIVATE tnfs_game)
    target_compile_options(test_game_list_edition PRIVATE ${TNFS_WARNINGS})
    add_test(NAME game_list_edition COMMAND test_game_list_edition)
    add_executable(test_config_name tests/test_config_name.c game/frontend/config.c)
    target_include_directories(test_config_name PRIVATE game .)
    target_link_libraries(test_config_name PRIVATE tnfs_game)
    target_compile_options(test_config_name PRIVATE ${TNFS_WARNINGS})
    add_test(NAME config_name COMMAND test_config_name)
    add_executable(test_text_entry_pad tests/test_text_entry_pad.c)
    target_include_directories(test_text_entry_pad PRIVATE game .)
    target_link_libraries(test_text_entry_pad PRIVATE tnfs_game)
    target_compile_options(test_text_entry_pad PRIVATE ${TNFS_WARNINGS})
    add_test(NAME text_entry_pad COMMAND test_text_entry_pad)
    add_executable(test_chat_pad tests/test_chat_pad.c)
    target_include_directories(test_chat_pad PRIVATE game .)
    target_link_libraries(test_chat_pad PRIVATE tnfs_game)
    target_compile_options(test_chat_pad PRIVATE ${TNFS_WARNINGS})
    add_test(NAME chat_pad COMMAND test_chat_pad)
    add_executable(test_joy_menu_key tests/test_joy_menu_key.c)
    target_include_directories(test_joy_menu_key PRIVATE game .)
    target_link_libraries(test_joy_menu_key PRIVATE tnfs_game)
    target_compile_options(test_joy_menu_key PRIVATE ${TNFS_WARNINGS})
    add_test(NAME joy_menu_key COMMAND test_joy_menu_key)
    add_executable(test_row_cars_behind tests/test_row_cars_behind.c)
    target_include_directories(test_row_cars_behind PRIVATE game .)
    target_link_libraries(test_row_cars_behind PRIVATE tnfs_game)
    target_compile_options(test_row_cars_behind PRIVATE ${TNFS_WARNINGS})
    add_test(NAME row_cars_behind COMMAND test_row_cars_behind)
    add_executable(test_track_cache_ring tests/test_track_cache_ring.c)
    target_include_directories(test_track_cache_ring PRIVATE game .)
    target_link_libraries(test_track_cache_ring PRIVATE tnfs_game)
    target_compile_options(test_track_cache_ring PRIVATE ${TNFS_WARNINGS})
    add_test(NAME track_cache_ring COMMAND test_track_cache_ring)
    add_executable(test_track_cache_window tests/test_track_cache_window.c)
    target_include_directories(test_track_cache_window PRIVATE game .)
    target_link_libraries(test_track_cache_window PRIVATE tnfs_game)
    target_compile_options(test_track_cache_window PRIVATE ${TNFS_WARNINGS})
    add_test(NAME track_cache_window COMMAND test_track_cache_window)
    add_executable(test_track_cache_small_ring tests/test_track_cache_small_ring.c)
    target_include_directories(test_track_cache_small_ring PRIVATE game .)
    target_link_libraries(test_track_cache_small_ring PRIVATE tnfs_game)
    target_compile_options(test_track_cache_small_ring PRIVATE ${TNFS_WARNINGS})
    add_test(NAME track_cache_small_ring COMMAND test_track_cache_small_ring)
    set_tests_properties(track_cache_small_ring PROPERTIES TIMEOUT 30)
    add_executable(test_follow_behind tests/test_follow_behind.c game/viewer/follow_behind.c game/viewer/follow_arm.c)
    target_include_directories(test_follow_behind PRIVATE game .)
    target_link_libraries(test_follow_behind PRIVATE tnfs_game)
    target_compile_options(test_follow_behind PRIVATE ${TNFS_WARNINGS})
    add_test(NAME follow_behind COMMAND test_follow_behind)
    add_executable(test_chase_no_cockpit tests/test_chase_no_cockpit.c)
    target_include_directories(test_chase_no_cockpit PRIVATE game .)
    target_link_libraries(test_chase_no_cockpit PRIVATE tnfs_game)
    target_compile_options(test_chase_no_cockpit PRIVATE ${TNFS_WARNINGS})
    add_test(NAME chase_no_cockpit COMMAND test_chase_no_cockpit)
    add_executable(test_follow_camera tests/test_follow_camera.c)
    target_include_directories(test_follow_camera PRIVATE game .)
    target_link_libraries(test_follow_camera PRIVATE tnfs_game)
    target_compile_options(test_follow_camera PRIVATE ${TNFS_WARNINGS})
    add_test(NAME follow_camera COMMAND test_follow_camera)
    add_executable(test_follow_yaw tests/test_follow_yaw.c)
    target_include_directories(test_follow_yaw PRIVATE game .)
    target_link_libraries(test_follow_yaw PRIVATE tnfs_game)
    target_compile_options(test_follow_yaw PRIVATE ${TNFS_WARNINGS})
    add_test(NAME follow_yaw COMMAND test_follow_yaw)
    add_executable(test_chase_cycle tests/test_chase_cycle.c)
    target_include_directories(test_chase_cycle PRIVATE game .)
    target_link_libraries(test_chase_cycle PRIVATE tnfs_game)
    target_compile_options(test_chase_cycle PRIVATE ${TNFS_WARNINGS})
    add_test(NAME chase_cycle COMMAND test_chase_cycle)
    add_executable(test_tv_camera tests/test_tv_camera.c)
    target_include_directories(test_tv_camera PRIVATE game .)
    target_link_libraries(test_tv_camera PRIVATE tnfs_game)
    target_compile_options(test_tv_camera PRIVATE ${TNFS_WARNINGS})
    add_test(NAME tv_camera COMMAND test_tv_camera)
    add_executable(test_replay_hold tests/test_replay_hold.c)
    target_include_directories(test_replay_hold PRIVATE game .)
    target_link_libraries(test_replay_hold PRIVATE tnfs_game)
    target_compile_options(test_replay_hold PRIVATE ${TNFS_WARNINGS})
    add_test(NAME replay_hold COMMAND test_replay_hold)
    add_executable(test_tv_label tests/test_tv_label.c)
    target_include_directories(test_tv_label PRIVATE game .)
    target_link_libraries(test_tv_label PRIVATE tnfs_game)
    target_compile_options(test_tv_label PRIVATE ${TNFS_WARNINGS})
    add_test(NAME tv_label COMMAND test_tv_label)
    add_executable(test_drive_tv tests/test_drive_tv.c game/viewer/drive_tv.c)
    target_include_directories(test_drive_tv PRIVATE game .)
    target_link_libraries(test_drive_tv PRIVATE tnfs_game)
    target_compile_options(test_drive_tv PRIVATE ${TNFS_WARNINGS})
    add_test(NAME drive_tv COMMAND test_drive_tv)
    add_executable(test_race_run tests/test_race_run.c)
    target_include_directories(test_race_run PRIVATE game .)
    target_link_libraries(test_race_run PRIVATE tnfs_game)
    target_compile_options(test_race_run PRIVATE ${TNFS_WARNINGS})
    add_test(NAME race_run COMMAND test_race_run)
    add_executable(test_race_detail tests/test_race_detail.c)
    target_include_directories(test_race_detail PRIVATE game .)
    target_link_libraries(test_race_detail PRIVATE tnfs_game)
    target_compile_options(test_race_detail PRIVATE ${TNFS_WARNINGS})
    add_test(NAME race_detail COMMAND test_race_detail)
    add_executable(test_car_shadow tests/test_car_shadow.c game/viewer/follow_arm.c)
    target_include_directories(test_car_shadow PRIVATE game .)
    target_link_libraries(test_car_shadow PRIVATE tnfs_game)
    target_compile_options(test_car_shadow PRIVATE ${TNFS_WARNINGS})
    add_test(NAME car_shadow COMMAND test_car_shadow)
    add_executable(test_soft_shadow tests/test_soft_shadow.c game/viewer/soft_shadow.c)
    target_include_directories(test_soft_shadow PRIVATE game .)
    target_link_libraries(test_soft_shadow PRIVATE tnfs_game)
    target_compile_options(test_soft_shadow PRIVATE ${TNFS_WARNINGS})
    add_test(NAME soft_shadow COMMAND test_soft_shadow)
    add_executable(test_drive_slide tests/test_drive_slide.c game/viewer/drive_slide.c)
    target_include_directories(test_drive_slide PRIVATE game . core)
    target_link_libraries(test_drive_slide PRIVATE tnfs_game)
    target_compile_options(test_drive_slide PRIVATE ${TNFS_WARNINGS})
    add_test(NAME drive_slide COMMAND test_drive_slide)
    add_executable(test_rivals_96 tests/test_rivals_96.c)
    target_include_directories(test_rivals_96 PRIVATE game . core)
    target_link_libraries(test_rivals_96 PRIVATE tnfs_game)
    target_compile_options(test_rivals_96 PRIVATE ${TNFS_WARNINGS})
    add_test(NAME rivals_96 COMMAND test_rivals_96)
    add_executable(test_rival_grip tests/test_rival_grip.c)
    target_include_directories(test_rival_grip PRIVATE game .)
    target_link_libraries(test_rival_grip PRIVATE tnfs_game)
    target_compile_options(test_rival_grip PRIVATE ${TNFS_WARNINGS})
    add_test(NAME rival_grip COMMAND test_rival_grip)
    add_executable(test_race_stats tests/test_race_stats.c game/viewer/race_stats.c)
    target_include_directories(test_race_stats PRIVATE game .)
    target_link_libraries(test_race_stats PRIVATE tnfs_game)
    target_compile_options(test_race_stats PRIVATE ${TNFS_WARNINGS})
    add_test(NAME race_stats COMMAND test_race_stats)
    add_executable(test_pedals_hud tests/test_pedals_hud.c game/viewer/pedals_hud.c)
    target_include_directories(test_pedals_hud PRIVATE game . core)
    target_link_libraries(test_pedals_hud PRIVATE tnfs_game)
    target_compile_options(test_pedals_hud PRIVATE ${TNFS_WARNINGS})
    add_test(NAME pedals_hud COMMAND test_pedals_hud)
    add_executable(test_drive_clock tests/test_drive_clock.c)
    target_include_directories(test_drive_clock PRIVATE game .)
    target_link_libraries(test_drive_clock PRIVATE tnfs_game)
    target_compile_options(test_drive_clock PRIVATE ${TNFS_WARNINGS})
    add_test(NAME drive_clock COMMAND test_drive_clock)
    add_executable(test_draw_rands tests/test_draw_rands.c game/viewer/draw_rands.c)
    target_include_directories(test_draw_rands PRIVATE game .)
    target_link_libraries(test_draw_rands PRIVATE tnfs_game)
    target_compile_options(test_draw_rands PRIVATE ${TNFS_WARNINGS})
    add_test(NAME draw_rands COMMAND test_draw_rands)
    add_executable(test_effect_scale tests/test_effect_scale.c)
    target_include_directories(test_effect_scale PRIVATE game .)
    target_link_libraries(test_effect_scale PRIVATE tnfs_game)
    target_compile_options(test_effect_scale PRIVATE ${TNFS_WARNINGS})
    add_test(NAME effect_scale COMMAND test_effect_scale)
    add_executable(test_cockpit_lights tests/test_cockpit_lights.c)
    target_include_directories(test_cockpit_lights PRIVATE game .)
    target_link_libraries(test_cockpit_lights PRIVATE tnfs_game)
    target_compile_options(test_cockpit_lights PRIVATE ${TNFS_WARNINGS})
    add_test(NAME cockpit_lights COMMAND test_cockpit_lights)
    add_executable(test_cockpit_frame_clip tests/test_cockpit_frame_clip.c)
    target_include_directories(test_cockpit_frame_clip PRIVATE game .)
    target_link_libraries(test_cockpit_frame_clip PRIVATE tnfs_game)
    target_compile_options(test_cockpit_frame_clip PRIVATE ${TNFS_WARNINGS})
    add_test(NAME cockpit_frame_clip COMMAND test_cockpit_frame_clip)
    add_executable(test_cockpit_digits tests/test_cockpit_digits.c)
    target_include_directories(test_cockpit_digits PRIVATE game .)
    target_link_libraries(test_cockpit_digits PRIVATE tnfs_game)
    target_compile_options(test_cockpit_digits PRIVATE ${TNFS_WARNINGS})
    add_test(NAME cockpit_digits COMMAND test_cockpit_digits)
    add_executable(test_cockpit_points tests/test_cockpit_points.c)
    target_include_directories(test_cockpit_points PRIVATE game .)
    target_link_libraries(test_cockpit_points PRIVATE tnfs_game)
    target_compile_options(test_cockpit_points PRIVATE ${TNFS_WARNINGS})
    add_test(NAME cockpit_points COMMAND test_cockpit_points)
    add_executable(test_cockpit_radar tests/test_cockpit_radar.c)
    target_include_directories(test_cockpit_radar PRIVATE game .)
    target_link_libraries(test_cockpit_radar PRIVATE tnfs_game)
    target_compile_options(test_cockpit_radar PRIVATE ${TNFS_WARNINGS})
    add_test(NAME cockpit_radar COMMAND test_cockpit_radar)
    add_executable(test_radar_dash tests/test_radar_dash.c)
    target_include_directories(test_radar_dash PRIVATE game .)
    target_link_libraries(test_radar_dash PRIVATE tnfs_game)
    target_compile_options(test_radar_dash PRIVATE ${TNFS_WARNINGS})
    add_test(NAME radar_dash COMMAND test_radar_dash)
    add_executable(test_drive_interp tests/test_drive_interp.c game/viewer/drive_interp.c)
    target_include_directories(test_drive_interp PRIVATE game)
    target_link_libraries(test_drive_interp PRIVATE tnfs_game)
    target_compile_options(test_drive_interp PRIVATE ${TNFS_WARNINGS})
    add_test(NAME drive_interp COMMAND test_drive_interp)
    add_executable(test_video_clip tests/input_swallow_stub.c tests/test_video_clip.c game/sys/video.c)
    target_include_directories(test_video_clip PRIVATE game)
    target_link_libraries(test_video_clip PRIVATE tnfs_game)
    target_compile_options(test_video_clip PRIVATE ${TNFS_WARNINGS})
    add_test(NAME video_clip COMMAND test_video_clip)
endif()

# A CD test's file list goes in a file ("@list", tests/test_args.h): a Windows command line holds 32 767 characters and the lists are thousands of paths
function(tnfs_cd_list var name)
    list(JOIN ARGN "\n" body)
    set(path "${CMAKE_BINARY_DIR}/cd_list_${name}.txt")
    file(WRITE "${path}" "${body}\n")
    set(${var} "@${path}" PARENT_SCOPE)
endfunction()

# Integration tests over the user's own CD data (original/ is gitignored).
if(NOT EMSCRIPTEN)
    file(GLOB_RECURSE TNFS_ASSET_FILES
        "${CMAKE_SOURCE_DIR}/original/*.QFS" "${CMAKE_SOURCE_DIR}/original/*.qfs"
        "${CMAKE_SOURCE_DIR}/original/*.FSH" "${CMAKE_SOURCE_DIR}/original/*.fsh"
        "${CMAKE_SOURCE_DIR}/original/*.FFN" "${CMAKE_SOURCE_DIR}/original/*.ffn")
    if(TNFS_ASSET_FILES)
        add_executable(test_assets tests/test_assets.c)
        target_link_libraries(test_assets PRIVATE tnfs_game)
        target_compile_options(test_assets PRIVATE ${TNFS_WARNINGS})
        tnfs_cd_list(asset_list assets ${TNFS_ASSET_FILES})
        add_test(NAME assets COMMAND test_assets ${asset_list})
    endif()

    file(GLOB TNFS_REPLAY_FILES "${CMAKE_SOURCE_DIR}/original/GAMEDATA/REPLAY/*.RPL")
    if(TNFS_REPLAY_FILES)
        add_test(NAME replay_image_cd COMMAND test_replay_image ${TNFS_REPLAY_FILES})
        add_test(NAME replay_launch_cd COMMAND test_replay_launch ${TNFS_REPLAY_FILES})
    endif()

    file(GLOB TNFS_CONFIG_DAT "${CMAKE_SOURCE_DIR}/original/GAMEDATA/CONFIG/CONFIG.DAT"
        "${CMAKE_SOURCE_DIR}/original/gamedata/config/config.dat")
    if(TNFS_CONFIG_DAT)
        list(GET TNFS_CONFIG_DAT 0 TNFS_CONFIG_DAT_FILE)
        add_test(NAME config_dat_cd COMMAND test_config_dat ${TNFS_CONFIG_DAT_FILE})
    endif()

    file(GLOB_RECURSE TNFS_QFS_FILES "${CMAKE_SOURCE_DIR}/original/*.QFS" "${CMAKE_SOURCE_DIR}/original/*.PBS"
        "${CMAKE_SOURCE_DIR}/original/*.PDN")
    if(TNFS_QFS_FILES)
        tnfs_cd_list(qfs_list qfs ${TNFS_QFS_FILES})
        add_test(NAME qfs_encode_cd COMMAND test_qfs_encode ${qfs_list})
    endif()
    file(GLOB_RECURSE TNFS_DOC_FILES "${CMAKE_SOURCE_DIR}/original/*.FAM" "${CMAKE_SOURCE_DIR}/original/*.CFM"
        "${CMAKE_SOURCE_DIR}/original/*.FSH" "${CMAKE_SOURCE_DIR}/original/*.QFS")
    if(TNFS_DOC_FILES)
        tnfs_cd_list(doc_list doc ${TNFS_DOC_FILES})
        add_test(NAME doc_cd COMMAND test_doc ${doc_list})
    endif()
    file(GLOB_RECURSE TNFS_SHPI_FILES "${CMAKE_SOURCE_DIR}/original/*.FSH" "${CMAKE_SOURCE_DIR}/original/*.QFS")
    if(TNFS_SHPI_FILES)
        # four parts side by side (every SHPI's PNG export is deflated at the deepest setting): each file goes to the part with the fewest bytes so far
        set(shpi_parts 1 2 3 4)
        foreach(part ${shpi_parts})
            set(shpi_bytes_${part} 0)
            set(shpi_files_${part} "")
        endforeach()
        foreach(shpi_file ${TNFS_SHPI_FILES})
            file(SIZE "${shpi_file}" shpi_size)
            set(shpi_to 1)
            foreach(part ${shpi_parts})
                if(shpi_bytes_${part} LESS shpi_bytes_${shpi_to})
                    set(shpi_to ${part})
                endif()
            endforeach()
            list(APPEND shpi_files_${shpi_to} "${shpi_file}")
            math(EXPR shpi_bytes_${shpi_to} "${shpi_bytes_${shpi_to}} + ${shpi_size}")
        endforeach()
        foreach(part ${shpi_parts})
            tnfs_cd_list(shpi_list shpi_${part} ${shpi_files_${part}})
            add_test(NAME shpi_exchange_cd_${part} COMMAND test_shpi_exchange ${shpi_list})
        endforeach()
    endif()
    file(GLOB_RECURSE TNFS_MESH_FILES "${CMAKE_SOURCE_DIR}/original/*.FAM" "${CMAKE_SOURCE_DIR}/original/*.CFM")
    if(TNFS_MESH_FILES)
        add_test(NAME mesh_exchange_cd COMMAND test_mesh_exchange ${TNFS_MESH_FILES})
    endif()
    file(GLOB_RECURSE TNFS_ALL_FILES "${CMAKE_SOURCE_DIR}/original/SIMDATA/*" "${CMAKE_SOURCE_DIR}/original/GAMEDATA/*"
        "${CMAKE_SOURCE_DIR}/original/FRONTEND/*")
    if(TNFS_ALL_FILES)
        # every game file round-trips, every fourth one in each of four tests side by side
        set(rx_total 0)
        foreach(part 1 2 3 4)
            set(rx_files "")
            set(rx_i 0)
            foreach(file IN LISTS TNFS_ALL_FILES)
                math(EXPR rx_of "${rx_i} % 4 + 1")
                if(rx_of EQUAL part)
                    list(APPEND rx_files "${file}")
                endif()
                math(EXPR rx_i "${rx_i} + 1")
            endforeach()
            list(LENGTH rx_files rx_n)
            math(EXPR rx_total "${rx_total} + ${rx_n}")
            add_test(NAME resource_exchange_cd_${part} COMMAND test_resource_exchange ${rx_files})
        endforeach()
        list(LENGTH TNFS_ALL_FILES rx_n)
        if(NOT rx_total EQUAL rx_n)
            message(FATAL_ERROR "resource_exchange_cd: the four parts hold ${rx_total} files of ${rx_n}")
        endif()
        add_test(NAME resource_exchange_cd_count COMMAND ${CMAKE_COMMAND} -DORIGINAL=${CMAKE_SOURCE_DIR}/original -P ${CMAKE_SOURCE_DIR}/tests/cd_files_count.cmake)
    endif()
    if(EXISTS "${CMAKE_SOURCE_DIR}/original/SIMDATA")
        add_test(NAME fam_build_cd COMMAND test_fam_build ${CMAKE_SOURCE_DIR}/original/SIMDATA/ETRACKFM/AL1_001.FAM)
    endif()
    # the 16 tracks in the four groups that track_light_fingerprint and car_lit_all_game run side by side; track_groups (no CD needed) checks they are the files of data/track_light, each once
    set(TNFS_TRACKS_AL "AL1 AL2 AL3 CL1")
    set(TNFS_TRACKS_CL "CL2 CL3 CY1 CY2")
    set(TNFS_TRACKS_CY "CY3 TR1 TR2 TR3")
    set(TNFS_TRACKS_TR "TR4 TR5 TR6 TR7")
    add_test(NAME track_groups COMMAND ${CMAKE_COMMAND} "-DTRACKS=${TNFS_TRACKS_AL} ${TNFS_TRACKS_CL} ${TNFS_TRACKS_CY} ${TNFS_TRACKS_TR}" -DDIR=${CMAKE_SOURCE_DIR}/data/track_light
             -P ${CMAKE_SOURCE_DIR}/tests/track_groups.cmake)
    add_test(NAME track_new_generic COMMAND sh ${CMAKE_SOURCE_DIR}/tests/track_new_generic.sh $<TARGET_FILE:tnfs-studio>)
    set_tests_properties(track_new_generic PROPERTIES TIMEOUT 300)
    add_test(NAME track_kit COMMAND sh ${CMAKE_SOURCE_DIR}/tests/track_kit.sh $<TARGET_FILE:tnfs-studio>)
    set_tests_properties(track_kit PROPERTIES TIMEOUT 300)
    if(EXISTS "${CMAKE_SOURCE_DIR}/original/SIMDATA")
        foreach(part cd edit car)
            add_test(NAME studio_cli_${part} COMMAND sh ${CMAKE_SOURCE_DIR}/tests/studio_cli.sh $<TARGET_FILE:tnfs-studio> ${CMAKE_SOURCE_DIR}/original)
            set_tests_properties(studio_cli_${part} PROPERTIES ENVIRONMENT "PART=${part}")
        endforeach()
    endif()
    if(EXISTS "${CMAKE_SOURCE_DIR}/original/SIMDATA")
        add_test(NAME mods_overlay COMMAND sh ${CMAKE_SOURCE_DIR}/tests/mods_overlay.sh $<TARGET_FILE:tnfs> $<TARGET_FILE:tnfs-studio> ${CMAKE_SOURCE_DIR}/original)
        # one test per part, so they run side by side; finish starts from giveup's player folder, replay, refusals and stock from
        # finish's (ctest's fixtures: asking for one runs those it starts from first)
        foreach(part quick giveup finish replay refusals stock)
            add_test(NAME car_piece_race_${part} COMMAND sh ${CMAKE_SOURCE_DIR}/tests/car_piece_race.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}
                     ${CMAKE_SOURCE_DIR}/original $<TARGET_FILE:tnfs-studio> ${part} ${CMAKE_CURRENT_BINARY_DIR}/car_piece_race_fixture)
            set_tests_properties(car_piece_race_${part} PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        endforeach()
        set_tests_properties(car_piece_race_giveup PROPERTIES FIXTURES_SETUP car_piece_giveup)
        set_tests_properties(car_piece_race_finish PROPERTIES FIXTURES_REQUIRED car_piece_giveup FIXTURES_SETUP car_piece_finish)
        set_tests_properties(car_piece_race_replay car_piece_race_refusals car_piece_race_stock PROPERTIES FIXTURES_REQUIRED car_piece_finish)
        # the time trial's ghost: a lap kept, loaded and reproduced, hidden, and none in Stock
        add_test(NAME ghost_race COMMAND sh ${CMAKE_SOURCE_DIR}/tests/ghost_race.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original)
        set_tests_properties(ghost_race PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        # dep59 step 3: an added car in the menus, one test per part so they run side by side
        foreach(part cards names modes_stock modes_restored steps replays)
            add_test(NAME car_card_menus_${part} COMMAND sh ${CMAKE_SOURCE_DIR}/tests/car_card_menus.sh $<TARGET_FILE:tnfs>
                     $<TARGET_FILE:tnfs-studio> ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/original ${part})
            set_tests_properties(car_card_menus_${part} PROPERTIES TIMEOUT 600)
        endforeach()
        add_test(NAME central_warrior_single COMMAND sh ${CMAKE_SOURCE_DIR}/tests/central_warrior_single.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original)
        set_tests_properties(central_warrior_single PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        add_test(NAME start_settings COMMAND sh ${CMAKE_SOURCE_DIR}/tests/start_settings.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original)   # Studio's "Change in the game..."
        set_tests_properties(start_settings PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        set_tests_properties(car_card_menus_names PROPERTIES PROCESSORS 3)   # its three walks side by side
        # decided 2026-11-23: the showcase's SETUP tile is the player's car's: on its page, not on a rival's (Stock and Restomod)
        foreach(profile restomod stock restored)   # a test each, side by side: two walks to the showcase apiece
            add_test(NAME showcase_setup_tile_${profile} COMMAND sh ${CMAKE_SOURCE_DIR}/tests/showcase_setup_tile.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/original)
            set_tests_properties(showcase_setup_tile_${profile} PROPERTIES TIMEOUT 900 SKIP_RETURN_CODE 77 ENVIRONMENT "PROFILES=${profile}")
        endforeach()
        # Escape on the showcase's video stops the video and not the showcase too (a key a movie ended on is swallowed: input_swallow_held)
        add_test(NAME showcase_video_esc COMMAND sh ${CMAKE_SOURCE_DIR}/tests/showcase_video_esc.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/original)
        set_tests_properties(showcase_video_esc PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
        # Escape held through a fade (a player's finger, 1.5 s) leaves the screen it was pressed on and not the next one too: video_fade_out swallows the held key
        add_test(NAME esc_held_fade COMMAND sh ${CMAKE_SOURCE_DIR}/tests/esc_held_fade.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/original)
        set_tests_properties(esc_held_fade PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
        # Stock and Restored show the original's screens: the front end's pictures against goldens (tests/golden/screens/<profile>), one game session per profile
        foreach(profile stock restored restored-16x9)   # a session each, side by side
            add_test(NAME stock_screens_golden_${profile} COMMAND sh ${CMAKE_SOURCE_DIR}/tests/stock_screens_golden.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/original)
            set_tests_properties(stock_screens_golden_${profile} PROPERTIES TIMEOUT 600 ENVIRONMENT "PROFILES=${profile}")
        endforeach()
        set_tests_properties(stock_screens_golden_stock PROPERTIES PROCESSORS 2)   # its race runs in a second session beside the screens' one
        # a tweak's tunnel fact is left out: the race is the same, tick for tick. The three races run side by side (A, B, C), then the compare reads them (the same 13 checks as the one script)
        set(trf_work ${CMAKE_BINARY_DIR}/tweak_race_facts_work)
        add_test(NAME tweak_race_facts_clean COMMAND ${CMAKE_COMMAND} -E remove_directory ${trf_work})
        set_tests_properties(tweak_race_facts_clean PROPERTIES FIXTURES_SETUP trf_clean)
        foreach(part A B C)
            add_test(NAME tweak_race_facts_${part} COMMAND sh ${CMAKE_SOURCE_DIR}/tests/tweak_race_facts.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/original ${part} ${trf_work})
            set_tests_properties(tweak_race_facts_${part} PROPERTIES TIMEOUT 900 FIXTURES_REQUIRED trf_clean FIXTURES_SETUP trf_${part})
        endforeach()
        add_test(NAME tweak_race_facts_compare COMMAND sh ${CMAKE_SOURCE_DIR}/tests/tweak_race_facts.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/original compare ${trf_work})
        set_tests_properties(tweak_race_facts_compare PROPERTIES TIMEOUT 300 FIXTURES_REQUIRED "trf_A;trf_B;trf_C")
        # dep59 step 4 (T11): editions in the menus, one test per game session (each part one boot)
        foreach(part menus modes race)
            add_test(NAME edition_menus_${part} COMMAND sh ${CMAKE_SOURCE_DIR}/tests/edition_menus.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}
                     ${CMAKE_SOURCE_DIR}/original ${part})
            set_tests_properties(edition_menus_${part} PROPERTIES TIMEOUT 600)
        endforeach()
        # the menu UI kit's measures (docs/ui-kit.md), against the CD's: the pager so far; skips (SKIP_RETURN_CODE 77) only without the CD
        add_test(NAME ui_kit_check COMMAND sh ${CMAKE_SOURCE_DIR}/tools/ui_kit_check.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}
                 ${CMAKE_SOURCE_DIR}/original)
        # PROCESSORS 4: it runs four game sessions side by side; counted as one it shared a 4 core runner with three more tests (failed once on CI's Intel Mac with the sanitizers)
        set_tests_properties(ui_kit_check PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77 PROCESSORS 4)
        # the light of the 16 tracks at the 4 times of day, hashed (game/race/track_light_fingerprint.h): a change of the files, the format or the generator shows here (about 75 s)
        # the 16 tracks in four groups that run side by side (TNFS_TRACKS_<group>; the script compares each group with its lines of the file)
        foreach(group AL CL CY TR)
            add_test(NAME track_light_fingerprint_${group} COMMAND sh ${CMAKE_SOURCE_DIR}/tests/track_light_fingerprint.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original
                     ${CMAKE_SOURCE_DIR}/tests/track_light_fingerprint.txt WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
            set_tests_properties(track_light_fingerprint_${group} PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77 PROCESSORS 4 ENVIRONMENT "TRACKS=${TNFS_TRACKS_${group}}")   # its four tracks run side by side
        endforeach()
        if(NOT WIN32)   # fork and pipes
            add_executable(test_live_mode tests/test_live_mode.c)
            target_link_libraries(test_live_mode PRIVATE tnfs_core)
            target_compile_options(test_live_mode PRIVATE ${TNFS_WARNINGS})
            add_test(NAME live_mode_game COMMAND test_live_mode $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original ${CMAKE_BINARY_DIR}/tests/live_mode)
            set_tests_properties(live_mode_game PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
        endif()
        add_test(NAME sun_shadow_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/sun_shadow_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(sun_shadow_game PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
        add_test(NAME light_rows_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/light_rows_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(light_rows_game PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
        add_test(NAME car_lit_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/car_lit_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(car_lit_game PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
        foreach(group AL CL CY TR)   # the same four groups, each in two halves of two tracks, side by side (48 runs: 6 a test)
            string(REPLACE " " ";" lit_tracks "${TNFS_TRACKS_${group}}")
            foreach(half 1 2)
                math(EXPR lit_from "2 * ${half} - 2")
                list(SUBLIST lit_tracks ${lit_from} 2 lit_half)
                list(JOIN lit_half " " lit_half)
                add_test(NAME car_lit_all_game_${group}${half} COMMAND sh ${CMAKE_SOURCE_DIR}/tests/car_lit_all_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
                set_tests_properties(car_lit_all_game_${group}${half} PROPERTIES TIMEOUT 1200 SKIP_RETURN_CODE 77 ENVIRONMENT "TRACKS=${lit_half}")
            endforeach()
        endforeach()
        add_test(NAME tunnel_mouth_road_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/tunnel_mouth_road_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(tunnel_mouth_road_game PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
        add_test(NAME reflectors_dawn_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/reflectors_dawn_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(reflectors_dawn_game PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
        add_test(NAME tunnel_lamps_views_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/tunnel_lamps_views_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})   # the car's lamps light in a tunnel in the cockpit and bumper views too
        set_tests_properties(tunnel_lamps_views_game PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77 PROCESSORS 2)   # two lanes of drives side by side
        if(TARGET test_editor_light_drive)
        add_test(NAME light_drive_results_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/light_drive_results_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original $<TARGET_FILE:test_editor_light_drive> WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(light_drive_results_game PROPERTIES TIMEOUT 700 SKIP_RETURN_CODE 77)
        add_test(NAME light_drive_setup_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/light_drive_setup_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original $<TARGET_FILE:test_editor_light_drive> WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        add_test(NAME first_start_boot_picture COMMAND sh ${CMAKE_SOURCE_DIR}/tests/first_start_boot_picture.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(first_start_boot_picture PROPERTIES TIMEOUT 150 SKIP_RETURN_CODE 77)
        set_tests_properties(light_drive_setup_game PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
        endif()
        add_test(NAME dash_light_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/dash_light_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(dash_light_game PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
        add_test(NAME dash_mask_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/dash_mask_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(dash_mask_game PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
        add_test(NAME door_mirrors_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/door_mirrors_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(door_mirrors_game PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        add_test(NAME dash_wide_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/dash_wide_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(dash_wide_game PROPERTIES TIMEOUT 900 SKIP_RETURN_CODE 77)   # two dozen drives, over 500 s under ASan on a busy machine
        add_test(NAME reflectors_day_weather_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/reflectors_day_weather_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})   # by day the reflectors shine in fog, not in rain or clear sun
        set_tests_properties(reflectors_day_weather_game PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77 PROCESSORS 3)   # its drives run three at a time
        add_test(NAME tunnel_gradient_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/tunnel_gradient_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(tunnel_gradient_game PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        add_test(NAME track_light_reversed_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/track_light_reversed_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(track_light_reversed_game PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        add_test(NAME portal_light_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/portal_light_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(portal_light_game PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        add_test(NAME portal_wall_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/portal_wall_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(portal_wall_game PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        add_test(NAME tunnel_gradient_ramp_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/tunnel_gradient_ramp_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(tunnel_gradient_ramp_game PROPERTIES TIMEOUT 900 SKIP_RETURN_CODE 77 PROCESSORS 4)
        add_test(NAME tunnel_mouth_ramp_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/tunnel_mouth_ramp_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(tunnel_mouth_ramp_game PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
        foreach(part dawn day dusk night)
            add_test(NAME tunnel_light_knobs_game_${part} COMMAND sh ${CMAKE_SOURCE_DIR}/tests/tunnel_light_knobs_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
            set_tests_properties(tunnel_light_knobs_game_${part} PROPERTIES TIMEOUT 900 SKIP_RETURN_CODE 77 PROCESSORS 4 ENVIRONMENT "PART=${part}")
        endforeach()
        add_test(NAME tunnel_own_look_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/tunnel_own_look_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(tunnel_own_look_game PROPERTIES TIMEOUT 900 SKIP_RETURN_CODE 77 PROCESSORS 4)
        add_test(NAME tunnel_night_light_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/tunnel_night_light_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(tunnel_night_light_game PROPERTIES TIMEOUT 900 SKIP_RETURN_CODE 77)
        add_test(NAME tunnel_mouth_band_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/tunnel_mouth_band_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(tunnel_mouth_band_game PROPERTIES TIMEOUT 900 SKIP_RETURN_CODE 77)
        add_test(NAME mouth_amber_line_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/mouth_amber_line_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(mouth_amber_line_game PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        add_test(NAME tunnel_mouth_lamp_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/tunnel_mouth_lamp_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(tunnel_mouth_lamp_game PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        add_test(NAME tunnel_mouth_strip_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/tunnel_mouth_strip_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(tunnel_mouth_strip_game PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        add_test(NAME mouth_asphalt_mix_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/mouth_asphalt_mix_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(mouth_asphalt_mix_game PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        add_test(NAME grey_road_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/grey_road_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(grey_road_game PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        add_test(NAME mouth_night_line_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/mouth_night_line_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(mouth_night_line_game PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        add_test(NAME shoulder_beam_line_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/shoulder_beam_line_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(shoulder_beam_line_game PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        add_test(NAME tunnel_step_unlit_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/tunnel_step_unlit_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(tunnel_step_unlit_game PROPERTIES TIMEOUT 900 SKIP_RETURN_CODE 77)
        add_test(NAME tunnel_gradient_tint_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/tunnel_gradient_tint_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(tunnel_gradient_tint_game PROPERTIES TIMEOUT 900 SKIP_RETURN_CODE 77)
        add_test(NAME tunnel_gradient_pool_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/tunnel_gradient_pool_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(tunnel_gradient_pool_game PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        set(pool_parts AL1_day_in AL1_day_out AL1_night_in AL1_night_out AL3_day_in AL3_day_out AL3_night_in AL3_night_out)   # one track, time of day and mouth each, side by side (each runs two games at once and takes two of ctest's slots); the script checks the list is its own cases
        list(JOIN pool_parts " " pool_list)
        foreach(part ${pool_parts})
            string(REPLACE "_" ";" pool "${part}")
            list(GET pool 0 pool_track)
            list(GET pool 1 pool_time)
            list(GET pool 2 pool_mouth)
            add_test(NAME tunnel_pool_lamps_game_${part} COMMAND sh ${CMAKE_SOURCE_DIR}/tests/tunnel_pool_lamps_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
            set_tests_properties(tunnel_pool_lamps_game_${part} PROPERTIES TIMEOUT 900 SKIP_RETURN_CODE 77 PROCESSORS 2 ENVIRONMENT "POOL_TRACK=${pool_track};POOL_TIME=${pool_time};POOL_MOUTH=${pool_mouth};POOL_PARTS=${pool_list};TNFS_POOL_JOBS=2")
        endforeach()
        add_test(NAME lamp_strip_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/lamp_strip_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(lamp_strip_game PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
        add_test(NAME lamp_full_light_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/lamp_full_light_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(lamp_full_light_game PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
        add_test(NAME light_prime_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/light_prime_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(light_prime_game PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77 PROCESSORS 2)   # each node's two drives run side by side
        add_test(NAME lamp_hue_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/lamp_hue_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(lamp_hue_game PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
        add_test(NAME vegas_night_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/vegas_night_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})   # Lost Vegas races at night whatever time of day is saved
        set_tests_properties(vegas_night_game PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        add_test(NAME intro_pointer_hidden COMMAND sh ${CMAKE_SOURCE_DIR}/tests/intro_pointer_hidden.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})   # the game's pointer is not on the intro's movies
        set_tests_properties(intro_pointer_hidden PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
        foreach(part night day)   # the night and the day halves of the same script, side by side
            add_test(NAME vegas_lamps_game_${part} COMMAND sh ${CMAKE_SOURCE_DIR}/tests/vegas_lamps_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
            set_tests_properties(vegas_lamps_game_${part} PROPERTIES TIMEOUT 1000 SKIP_RETURN_CODE 77 ENVIRONMENT "PART=${part}")
        endforeach()
        add_test(NAME tunnel_time_hue_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/tunnel_time_hue_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR} WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})   # in a file's tunnel the dawn's and dusk's hue is taken back (white Colour: CY1 1110 about as neutral as at day)
        set_tests_properties(tunnel_time_hue_game PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        foreach(part early late)
            add_test(NAME tunnel_look_tint_game_${part} COMMAND sh ${CMAKE_SOURCE_DIR}/tests/tunnel_look_tint_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR} WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})   # an unlit tunnel (lamps 0) keeps its tunnel_look colour at the four times of day
            set_tests_properties(tunnel_look_tint_game_${part} PROPERTIES TIMEOUT 900 SKIP_RETURN_CODE 77 PROCESSORS 4 ENVIRONMENT "PART=${part}")
        endforeach()
        add_test(NAME portal_faces_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/portal_faces_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})   # a tunnel's portal on both mouths: TR3 reversed shows the far one, by default, not with TNFS_PORTAL_BOTH=0
        set_tests_properties(portal_faces_game PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        add_test(NAME car_lamps_by_mask_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/car_lamps_by_mask_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})   # a car with masks lights its brake lamps by the masks alone in Restomod (the Viper with its oval moved), Stock and Restored keep the exe's
        set_tests_properties(car_lamps_by_mask_game PROPERTIES TIMEOUT 900 SKIP_RETURN_CODE 77)
        add_test(NAME tunnel_flare_crest COMMAND sh ${CMAKE_SOURCE_DIR}/tests/tunnel_flare_crest.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(tunnel_flare_crest PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
        add_test(NAME tunnel_flare_hidden COMMAND sh ${CMAKE_SOURCE_DIR}/tests/tunnel_flare_hidden.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})   # no halo on the mountain in front of a tunnel's lamps (TR3)
        set_tests_properties(tunnel_flare_hidden PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77 PROCESSORS 2)   # its two drives run side by side
        add_test(NAME hud_cycle_walk COMMAND sh ${CMAKE_SOURCE_DIR}/tests/hud_cycle_walk.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})   # Restomod's F7 cycles the HUD (the top row gone at step 3), Stock's F7 leaves it
        set_tests_properties(hud_cycle_walk PROPERTIES TIMEOUT 900 SKIP_RETURN_CODE 77 PROCESSORS 2)   # its two modes run side by side
        add_test(NAME tunnel_flare_flicker COMMAND sh ${CMAKE_SOURCE_DIR}/tests/tunnel_flare_flicker.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(tunnel_flare_flicker PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
        add_test(NAME tunnel_flare_fade COMMAND sh ${CMAKE_SOURCE_DIR}/tests/tunnel_flare_fade.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(tunnel_flare_fade PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
        add_test(NAME car_tunnel_lamps_off_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/car_tunnel_lamps_off_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(car_tunnel_lamps_off_game PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77 PROCESSORS 2)   # its two drives run side by side
        add_test(NAME car_tunnel_light_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/car_tunnel_light_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})   # the car in the shipped tunnels: darker than outside, alternating under lamps
        set_tests_properties(car_tunnel_light_game PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77 PROCESSORS 4)   # its five drives run side by side
        add_test(NAME sky_glow_heading COMMAND sh ${CMAKE_SOURCE_DIR}/tests/sky_glow_heading.sh $<TARGET_FILE:sky_glow> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(sky_glow_heading PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)
        # dep59 step 5 (T7g): a whole race on an added track from the menus, to its results
        add_test(NAME edition_menus_trackrace COMMAND sh ${CMAKE_SOURCE_DIR}/tests/edition_menus.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}
                 ${CMAKE_SOURCE_DIR}/original trackrace $<TARGET_FILE:tnfs-studio>)
        set_tests_properties(edition_menus_trackrace PROPERTIES TIMEOUT 600)
        # dep59 step 5 (T8): two installed track pieces in an edition of them alone, the menus' walk of them, one test per game session
        foreach(part central race conditions card page best_times reverse mirror)
            add_test(NAME track_menus_${part} COMMAND sh ${CMAKE_SOURCE_DIR}/tests/track_menus.sh $<TARGET_FILE:tnfs> $<TARGET_FILE:tnfs-studio>
                     ${CMAKE_SOURCE_DIR}/original ${part})
            set_tests_properties(track_menus_${part} PROPERTIES TIMEOUT 600)
        endforeach()
        # dep59 Lunar (L9): Lunar Springs from the menus, one test per game session: a race to its results, and its Best Times
        foreach(part race pause best_times)
            add_test(NAME lunar_menus_${part} COMMAND sh ${CMAKE_SOURCE_DIR}/tests/lunar_menus.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original ${part})
            set_tests_properties(lunar_menus_${part} PROPERTIES TIMEOUT 600)
        endforeach()
        # dep59 step 5 (T8): an added track's run to its finish, its record, its replay and the replay's refusals
        add_test(NAME track_piece_run COMMAND sh ${CMAKE_SOURCE_DIR}/tests/track_piece.sh $<TARGET_FILE:tnfs> $<TARGET_FILE:tnfs-studio> ${CMAKE_SOURCE_DIR}/original)
        set_tests_properties(track_piece_run PROPERTIES TIMEOUT 900)
        add_test(NAME car_own_behaviour COMMAND sh ${CMAKE_SOURCE_DIR}/tests/car_own_behaviour.sh $<TARGET_FILE:tnfs> $<TARGET_FILE:tnfs-studio> ${CMAKE_SOURCE_DIR}/original)
        set_tests_properties(car_own_behaviour PROPERTIES TIMEOUT 600)
        add_test(NAME popup_headlights_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/popup_headlights_game.sh $<TARGET_FILE:tnfs> $<TARGET_FILE:tnfs-studio> ${CMAKE_SOURCE_DIR}/tests/car_import ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data "$<$<TARGET_EXISTS:tnfs-track-editor>:$<TARGET_FILE:tnfs-track-editor>>")
        set_tests_properties(popup_headlights_game PROPERTIES TIMEOUT 600)
        add_test(NAME track_new COMMAND sh ${CMAKE_SOURCE_DIR}/tests/track_new.sh $<TARGET_FILE:tnfs> $<TARGET_FILE:tnfs-studio> ${CMAKE_SOURCE_DIR}/original)
        set_tests_properties(track_new PROPERTIES PROCESSORS 2)   # its shots run two at a time
        add_test(NAME track_piece_drive COMMAND sh ${CMAKE_SOURCE_DIR}/tests/track_piece_drive.sh $<TARGET_FILE:tnfs> $<TARGET_FILE:tnfs-studio> ${CMAKE_SOURCE_DIR}/original)
        add_test(NAME race_field_settings COMMAND sh ${CMAKE_SOURCE_DIR}/tests/race_field_settings.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original)
        add_test(NAME police_car_race COMMAND sh ${CMAKE_SOURCE_DIR}/tests/police_car_race.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original $<TARGET_FILE:tnfs-studio>)
        set_tests_properties(police_car_race PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        add_test(NAME replay_police COMMAND sh ${CMAKE_SOURCE_DIR}/tests/replay_police.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original)
        add_test(NAME traffic_colours_race COMMAND sh ${CMAKE_SOURCE_DIR}/tests/traffic_colours_race.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original)
        add_test(NAME track_piece_drive_names COMMAND sh ${CMAKE_SOURCE_DIR}/tests/track_piece_drive_names.sh $<TARGET_FILE:tnfs> $<TARGET_FILE:tnfs-studio> ${CMAKE_SOURCE_DIR}/original)
        add_test(NAME pause_map_added COMMAND sh ${CMAKE_SOURCE_DIR}/tests/pause_map_added.sh $<TARGET_FILE:tnfs> $<TARGET_FILE:tnfs-studio> ${CMAKE_SOURCE_DIR}/original)
        add_test(NAME track_kit_cd COMMAND sh ${CMAKE_SOURCE_DIR}/tests/track_kit_cd.sh $<TARGET_FILE:tnfs-studio> $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)
        set_tests_properties(track_kit_cd PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        add_test(NAME track_kit_circuit_cd COMMAND sh ${CMAKE_SOURCE_DIR}/tests/track_kit_circuit_cd.sh $<TARGET_FILE:tnfs-studio> $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)
        set_tests_properties(track_kit_circuit_cd PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        add_test(NAME track_clone_frames_cd COMMAND sh ${CMAKE_SOURCE_DIR}/tests/track_clone_frames_cd.sh $<TARGET_FILE:tnfs-studio> $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)
        set_tests_properties(track_clone_frames_cd PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        if(TARGET tnfs-track-editor AND NOT WIN32)   # the Studio's two happy paths end to end, with the real game (sh scripts with python3)
            foreach(part a b)   # a: the loop project's path to the game; b: the other projects (the script's usage line)
                add_test(NAME editor_e2e_track_${part} COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_e2e_track.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original ${part})
                set_tests_properties(editor_e2e_track_${part} PROPERTIES TIMEOUT 300)
            endforeach()
            add_test(NAME editor_hill_race COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_hill_race.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original)   # dep95 step 8: a hill drawn in the editor, built, installed and raced: the camera's height at the foot, the crest and the way down
            set_tests_properties(editor_hill_race PROPERTIES TIMEOUT 300)
            add_test(NAME editor_model_race COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_model_race.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original)   # the author's own 3D model on a from-scratch track, seen in the race
            set_tests_properties(editor_model_race PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
            add_test(NAME editor_drive_dialog COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_drive_dialog.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)   # Studio M3 PR5: the Drive dialog's choice of an own track with a car of the game, kept per project
            set_tests_properties(editor_drive_dialog PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
            add_test(NAME editor_dash_drive COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_dash_drive.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)   # the car page's dash view shortcuts: day / night, rain, the window's shape, one click
            set_tests_properties(editor_dash_drive PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
            add_test(NAME editor_drive_settings COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_drive_settings.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR}/original)   # Settings > Drive settings: the installed game's, a mode's copy, changed in the game
            set_tests_properties(editor_drive_settings PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
            add_test(NAME editor_drive_classes COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_drive_classes.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)   # Studio M3: an own car on a game's track, and an own track with an own car, against the real game
            set_tests_properties(editor_drive_classes PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
            add_test(NAME editor_circuit_drive COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_circuit_drive.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)   # M9 PR5: a Studio circuit's Drive (two laps) and its race to the finish
            set_tests_properties(editor_circuit_drive PROPERTIES TIMEOUT 400 SKIP_RETURN_CODE 77)
            foreach(part a b)
                add_test(NAME editor_e2e_car_${part} COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_e2e_car.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data ${part})
                set_tests_properties(editor_e2e_car_${part} PROPERTIES TIMEOUT 300)
            endforeach()
            foreach(part cars_a cars_b tracks_a tracks_b)
                add_test(NAME editor_copy_originals_${part} COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_copy_originals.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR})   # Copy to game repo for the 22 original cars and the 16 tracks, a clean temp workspace, nothing edited
                set_tests_properties(editor_copy_originals_${part} PROPERTIES TIMEOUT 900 SKIP_RETURN_CODE 77 ENVIRONMENT "PART=${part}")
            endforeach()
            foreach(part cars_a cars_b cars_c cars_d tracks_a tracks_b)   # Edit tweak step 1: Apply of a tweak folder = Copy to game repo, byte for byte, 20 cars + 16 tracks
                add_test(NAME editor_tweak_parity_${part} COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_tweak_parity.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR} ${part})
                set_tests_properties(editor_tweak_parity_${part} PROPERTIES TIMEOUT 1800 SKIP_RETURN_CODE 77)
            endforeach()
            foreach(part track cars)
                add_test(NAME editor_tweak_list_${part} COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_tweak_list.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR})   # Edit tweak step 2: the list, Open, the Tweak panel, Apply, Replace / Skip / Cancel, a traffic car, an old workspace; needs the game's files
                set_tests_properties(editor_tweak_list_${part} PROPERTIES TIMEOUT 900 SKIP_RETURN_CODE 77 ENVIRONMENT "PART=${part}")
            endforeach()
            add_test(NAME editor_drive_tweak_texture COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_drive_tweak_texture.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)   # Studio M3 PR2: Test drive of an original car takes its tweak as a piece, no TNFS_CAR_MASKS
            set_tests_properties(editor_drive_tweak_texture PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
            add_test(NAME editor_tweak_pack COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_tweak_pack.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR} $<TARGET_FILE:tnfs> $<TARGET_FILE:tnfs-studio>)   # Edit tweak step 4: Pack zip and Check; the zip installs and the race reads its light; needs the game's files
            set_tests_properties(editor_tweak_pack PROPERTIES TIMEOUT 900)
            foreach(part a b)   # Edit tweak flows the list/parity tests leave: the list with tweaks, reopening, a track mask, Replace/Skip/Cancel on a car with several masks and with colors, Apply with nothing new; needs the game's files
                add_test(NAME editor_tweak_flows_${part} COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_tweak_flows.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR} ${part})
                set_tests_properties(editor_tweak_flows_${part} PROPERTIES TIMEOUT 900)
            endforeach()
            add_test(NAME editor_first_start_flow COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_first_start_flow.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR} $<TARGET_FILE:tnfs>)   # the first start end to end: the game's folder asked once, Edit tweak, a car's mask, Check, Pack zip, installed, raced; needs the game's files
            set_tests_properties(editor_first_start_flow PROPERTIES TIMEOUT 900 SKIP_RETURN_CODE 77)
            add_test(NAME editor_tweak_game_data COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_tweak_game_data.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR})   # Edit tweak > Track on an installed app: no repo -> the game's own data/; the repo kept in workspace.txt is applied at start; needs the game's files
            set_tests_properties(editor_tweak_game_data PROPERTIES TIMEOUT 600)
            add_test(NAME editor_original_psd_newer COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_original_psd_newer.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data $<TARGET_FILE:make_test_psd>)   # our ANSX: the game's own PNG with no manifest gives way to a newer PSD, an edited one is kept, Regenerate from PSD is enabled
            set_tests_properties(editor_original_psd_newer PROPERTIES TIMEOUT 600)
            add_test(NAME editor_car_dash_psd COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_car_dash_psd.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)   # Masks > Create dash PSD, converted by itself, the night mask unchanged
            set_tests_properties(editor_car_dash_psd PROPERTIES TIMEOUT 600)
            add_test(NAME editor_e2e_diablo COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_e2e_diablo.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)   # the Diablo from the game files with the panels clicked
            set_tests_properties(editor_e2e_diablo PROPERTIES TIMEOUT 300)
            foreach(part axxess copmust)
                add_test(NAME editor_traffic_car_panel_${part} COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_traffic_car_panel.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)   # a traffic car and the police car: the Car panel offers the masks only, true status, Check, Copy and Test drive; the Diablo keeps Add color
                set_tests_properties(editor_traffic_car_panel_${part} PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77 ENVIRONMENT "PART=${part}")
            endforeach()
            foreach(part ansx ldiabl tracks)   # a copy of our migrated workspace (skips without the backup): two original cars and AL1 through the flows, side by side
                add_test(NAME editor_real_workspace_${part} COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_real_workspace.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)
                set_tests_properties(editor_real_workspace_${part} PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77 ENVIRONMENT "PART=${part}")
            endforeach()
            add_test(NAME editor_e2e_cockpit COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_e2e_cockpit.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)
            set_tests_properties(editor_e2e_cockpit PROPERTIES TIMEOUT 300)
            add_test(NAME editor_import_race COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_import_race.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs> $<TARGET_FILE:tnfs-studio> $<TARGET_FILE:test_editor_aw6_import> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)
            set_tests_properties(editor_import_race PROPERTIES TIMEOUT 300)
            add_test(NAME editor_e2e_kit COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_e2e_kit.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data $<TARGET_FILE:tnfs-studio>)
            set_tests_properties(editor_e2e_kit PROPERTIES TIMEOUT 300)
            if(TARGET tnfs-launcher-catalogue AND Python3_FOUND)   # a car from the Studio through the catalogue to the race: installed, updated, withdrawn
                add_test(NAME manager_catalogue_drive COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_SOURCE_DIR}/tests/manager_catalogue_drive.py $<TARGET_FILE:tnfs-launcher-catalogue>
                    $<TARGET_FILE:catalogue_sign> $<TARGET_FILE:catalogue_index> $<TARGET_FILE:tnfs> $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR})
                set_tests_properties(manager_catalogue_drive PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
            endif()
            add_test(NAME editor_kit_drive COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_kit_drive.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data $<TARGET_FILE:tnfs-studio>)   # Drive from a kit's Light step: the stage shown, raced by the real game
            set_tests_properties(editor_kit_drive PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
            add_test(NAME editor_track_ab COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_track_ab.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data $<TARGET_FILE:tnfs-studio>)   # a whole track's A/B with the original: both photos at the picked node, real game
            set_tests_properties(editor_track_ab PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
            add_test(NAME editor_retouch_ab COMMAND sh ${CMAKE_SOURCE_DIR}/tests/editor_retouch_ab.sh $<TARGET_FILE:tnfs-track-editor> $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)   # a retouched track's A/B with the original, real game
            set_tests_properties(editor_retouch_ab PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        endif()
        add_test(NAME car_new COMMAND sh ${CMAKE_SOURCE_DIR}/tests/car_new.sh $<TARGET_FILE:tnfs-studio> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data $<TARGET_FILE:tnfs>)
        add_test(NAME car_card COMMAND sh ${CMAKE_SOURCE_DIR}/tests/car_card.sh $<TARGET_FILE:tnfs> $<TARGET_FILE:tnfs-studio> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)
        # a host on the network whose track word is past the nine (T0): the client leaves before the race and says why; one test
        # per word, each on its own ports, one at a time (a client lists every game on the machine and could pick another's); the
        # ports here are where the script starts looking: it takes the first block no other run holds (tools/link_loopback.sh), so
        # two ctests of one machine, of any worktree, do not meet
        # Multiplayer with its UDP port taken (a free one found and claimed by tools/free_udp_ports.py): Game Mode says so and stays
        add_test(NAME net_port_taken COMMAND bash ${CMAKE_SOURCE_DIR}/tests/net_port_taken.sh $<TARGET_FILE_DIR:tnfs>)
        set_tests_properties(net_port_taken PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
        # the Multiplayer screen's tiles and its join and watch boxes, nobody there
        add_test(NAME net_tiles_walk COMMAND bash ${CMAKE_SOURCE_DIR}/tests/net_tiles_walk.sh $<TARGET_FILE_DIR:tnfs>)
        set_tests_properties(net_tiles_walk PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
        add_test(NAME host_internet_walk COMMAND bash ${CMAKE_SOURCE_DIR}/tests/host_internet_walk.sh $<TARGET_FILE_DIR:tnfs>)
        set_tests_properties(host_internet_walk PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
        add_test(NAME host_command_line_walk COMMAND bash ${CMAKE_SOURCE_DIR}/tests/host_command_line_walk.sh $<TARGET_FILE_DIR:tnfs>)
        set_tests_properties(host_command_line_walk PROPERTIES TIMEOUT 400 SKIP_RETURN_CODE 77 PROCESSORS 2)   # its two games side by side
        # the game played with a gamepad alone: boot, a race and its Pause menu, quit, out (the input script's ms:PAD)
        add_test(NAME pad_only_walk COMMAND bash ${CMAKE_SOURCE_DIR}/tests/pad_only_walk.sh $<TARGET_FILE_DIR:tnfs>)
        set_tests_properties(pad_only_walk PROPERTIES TIMEOUT 400 RESOURCE_LOCK link_loopback SKIP_RETURN_CODE 77)
        add_test(NAME net_menu_sound_walk COMMAND bash ${CMAKE_SOURCE_DIR}/tests/net_menu_sound_walk.sh $<TARGET_FILE_DIR:tnfs>)
        set_tests_properties(net_menu_sound_walk PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        # leaving a link game, each machine on its own ports: the host's window is closed, and the guest comes to the Multiplayer screen and is
        # told which (tools/link_loopback.sh). The host killed, the join after a race, a guest killed in a game of three (and the join after it),
        # a guest quitting from the pause menu (in a game of two and of three), the host's last guest quitting (its game opens again and another
        # joins) and a guest's loop held mid-race are test_net_link_sim's scenarios
        add_test(NAME net_quit_host_close COMMAND env BASE_PORT=15220 STEP_TIMEOUT=300 RACE_TIMEOUT=900
            bash ${CMAKE_SOURCE_DIR}/tools/link_loopback.sh $<TARGET_FILE_DIR:tnfs> hostclose ${CMAKE_BINARY_DIR}/net_quit_host_close)
        set_tests_properties(net_quit_host_close PROPERTIES TIMEOUT 1200 RESOURCE_LOCK link_loopback)
        # a guest's window closed in the race: no question, the guest leaves by the normal exit as the race's own leave does, the others are told it left
        add_test(NAME net_guest_close COMMAND env CLIENTS=2 BASE_PORT=15260 STEP_TIMEOUT=300 RACE_TIMEOUT=900
            bash ${CMAKE_SOURCE_DIR}/tools/link_loopback.sh $<TARGET_FILE_DIR:tnfs> guestclose ${CMAKE_BINARY_DIR}/net_guest_close)
        set_tests_properties(net_guest_close PROPERTIES TIMEOUT 1200 RESOURCE_LOCK link_loopback)
        # the host's window closed in the race: the host exits by itself, every guest is told the host closed the game
        add_test(NAME net_host_window COMMAND env BASE_PORT=15300 STEP_TIMEOUT=300 RACE_TIMEOUT=900
            bash ${CMAKE_SOURCE_DIR}/tools/link_loopback.sh $<TARGET_FILE_DIR:tnfs> hostwindow ${CMAKE_BINARY_DIR}/net_host_window)
        set_tests_properties(net_host_window PROPERTIES TIMEOUT 1200 RESOURCE_LOCK link_loopback)
        # leaving a game's Control Central on purpose (Esc and Yes) goes one level up, to Multiplayer, for the host and for a guest (whose host is then gone: told, and there too)
        add_test(NAME net_kick_lobby COMMAND env BASE_PORT=15380 STEP_TIMEOUT=300 RACE_TIMEOUT=300
            bash ${CMAKE_SOURCE_DIR}/tools/link_loopback.sh $<TARGET_FILE_DIR:tnfs> kick ${CMAKE_BINARY_DIR}/net_kick_lobby)
        set_tests_properties(net_kick_lobby PROPERTIES TIMEOUT 900 RESOURCE_LOCK link_loopback)   # the host kicks its guest out of the lobby: Multiplayer, not Game Mode
        # the invite rate: a typed join's race clock four times faster (CLOCK_RATE, loopback only); twice under the sanitizers: at rate 4 an ASan guest
        # acks slower than the host sends. Rate 1 on macOS: on the Apple Silicon runners at rate 4 a guest's
        # car, driven by the test's autopilot, steers late, crashes and crawls, and the race never ends (a diag run of 2026-12-08, the Nightly's signal job of -09);
        # at rate 1 the same race passed there in 310 s. The sanitizers keep rate 2 there too
        set(invite_rate 4)
        if(APPLE)
            set(invite_rate 1)
        endif()
        if(CMAKE_C_FLAGS MATCHES "-fsanitize")
            set(invite_rate 2)
        endif()
        # Join a race's CONNECT (TYPED=1): the guest types the host's address in HOST IP's dialog and clicks CONNECT, no --net-host, no
        # games box; on LAN (IP:PORT) a whole race at the invite rate. On INTERNET with the key (IP:PORT#KEY turns the type) nobody races: the guest
        # reaches Control Central and the host kicks it (mode kick). An encrypted race is test_net_link_sim's, a typed join's race net_join_typed's
        # (ASan 163 s to about 45 s)
        add_test(NAME net_join_typed COMMAND env CLOCK_RATE=${invite_rate} BASE_PORT=15480 TYPED=1 STEP_TIMEOUT=300 RACE_TIMEOUT=600
            bash ${CMAKE_SOURCE_DIR}/tools/link_loopback.sh $<TARGET_FILE_DIR:tnfs> finish ${CMAKE_BINARY_DIR}/net_join_typed)
        set_tests_properties(net_join_typed PROPERTIES TIMEOUT 900 RESOURCE_LOCK link_loopback)
        # two players and the host's Single race, Traffic on: both race the 13 cars (the two, six rivals, five traffic cars) to the end; the guest's
        # own setting stays off (a click on the race type's arrow picks Single race)
        add_test(NAME net_single_traffic COMMAND env CLOCK_RATE=${invite_rate} BASE_PORT=15620 STEP_TIMEOUT=300 RACE_TIMEOUT=900 HOST_CFG=single_race_traffic=1
            EXPECT_CARS=13 HOST_STEPS=1000:CLICK:317:352 bash ${CMAKE_SOURCE_DIR}/tools/link_loopback.sh $<TARGET_FILE_DIR:tnfs> finish ${CMAKE_BINARY_DIR}/net_single_traffic)
        set_tests_properties(net_single_traffic PROPERTIES TIMEOUT 1800 RESOURCE_LOCK link_loopback)
        add_test(NAME net_join_typed_key COMMAND env BASE_PORT=15500 TYPED=1 NET_KEY=K7QM-2FXD-9RTA-HC4P STEP_TIMEOUT=300 RACE_TIMEOUT=300
            bash ${CMAKE_SOURCE_DIR}/tools/link_loopback.sh $<TARGET_FILE_DIR:tnfs> kick ${CMAKE_BINARY_DIR}/net_join_typed_key)
        set_tests_properties(net_join_typed_key PROPERTIES TIMEOUT 900 RESOURCE_LOCK link_loopback)
        # a host that cancels its game's Control Central, goes Back from Multiplayer and starts a single player race: no link game left (0.13.0's host cancel bug)
        add_test(NAME net_host_back_single COMMAND sh ${CMAKE_SOURCE_DIR}/tests/net_host_back_single.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original)
        set_tests_properties(net_host_back_single PROPERTIES TIMEOUT 900 RESOURCE_LOCK link_loopback SKIP_RETURN_CODE 77)
        # the host's Warrior decides for the session (session_rules.h): its Warrior off, a guest whose own mode and level would offer it picks its car with the arrows and
        # they go past it (no car 11); on the build before it the guest reached it. Nobody races (WARRIOR_RACE=0): the run ends once the guest's last pick has
        # reached the host (a race at CLOCK_RATE 4 took 100 s in Release, 138 s on Windows, 184 s under ASan). The race, and the other two cases (the host's
        # on, a Stock host), are tools/link_loopback_warrior.sh, run every night (nightly-checks.yml's warrior-link: all three, 17 min in Release)
        add_test(NAME net_warrior_host_off COMMAND env WARRIOR_RACE=0 WARRIOR_HOST_CFG=unlock_level=0 WARRIOR_EXPECT=no BASE_PORT=15400 STEP_TIMEOUT=300 RACE_TIMEOUT=300
            bash ${CMAKE_SOURCE_DIR}/tools/link_loopback.sh $<TARGET_FILE_DIR:tnfs> warrior ${CMAKE_BINARY_DIR}/net_warrior_host_off)
        set_tests_properties(net_warrior_host_off PROPERTIES TIMEOUT 900 RESOURCE_LOCK link_loopback)
        foreach(leaver client:15340 host:15360)
            string(REPLACE ":" ";" leaver ${leaver})
            list(GET leaver 0 leaver_name)
            list(GET leaver 1 leaver_port)
            add_test(NAME net_leave_central_${leaver_name} COMMAND env ASKER=${leaver_name} BASE_PORT=${leaver_port} STEP_TIMEOUT=300 RACE_TIMEOUT=300
                bash ${CMAKE_SOURCE_DIR}/tools/link_loopback.sh $<TARGET_FILE_DIR:tnfs> leavecentral ${CMAKE_BINARY_DIR}/net_leave_central_${leaver_name})
            set_tests_properties(net_leave_central_${leaver_name} PROPERTIES TIMEOUT 900 RESOURCE_LOCK link_loopback)
        endforeach()
        add_test(NAME model_build COMMAND sh ${CMAKE_SOURCE_DIR}/tests/model_build.sh $<TARGET_FILE:tnfs> $<TARGET_FILE:tnfs-studio> $<TARGET_FILE:model_build_piece> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)
        # one test per part, side by side; tri starts from before's player folder (a ctest fixture)
        foreach(part cars tweak before tri stock)
            add_test(NAME mod_install_game_${part} COMMAND sh ${CMAKE_SOURCE_DIR}/tests/mod_install.sh $<TARGET_FILE:tnfs> $<TARGET_FILE:tnfs-studio>
                     ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data ${part} ${CMAKE_CURRENT_BINARY_DIR}/mod_install_fixture)
            set_tests_properties(mod_install_game_${part} PROPERTIES TIMEOUT 600)
        endforeach()
        set_tests_properties(mod_install_game_before PROPERTIES FIXTURES_SETUP mod_install_before)
        set_tests_properties(mod_install_game_tri PROPERTIES FIXTURES_REQUIRED mod_install_before)
        add_test(NAME car_import_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/car_import.sh $<TARGET_FILE:tnfs> $<TARGET_FILE:tnfs-studio> ${CMAKE_SOURCE_DIR}/tests/car_import ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data $<TARGET_FILE:blender_like_tool>)
        add_test(NAME car_resize_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/car_resize.sh $<TARGET_FILE:tnfs> $<TARGET_FILE:tnfs-studio> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data $<TARGET_FILE:blender_like_tool>)
        add_test(NAME car_texture_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/car_texture.sh $<TARGET_FILE:tnfs> $<TARGET_FILE:tnfs-studio> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data $<TARGET_FILE:blender_like_tool>)
        add_test(NAME car_kit_cli COMMAND sh ${CMAKE_SOURCE_DIR}/tests/car_kit_cli.sh $<TARGET_FILE:tnfs-studio> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data)
        set_tests_properties(car_kit_cli PROPERTIES TIMEOUT 300)
        add_test(NAME car_kit_migrate COMMAND sh ${CMAKE_SOURCE_DIR}/tests/car_kit_migrate.sh $<TARGET_FILE:tnfs-studio> ${CMAKE_SOURCE_DIR}/editor/art/empty_car ${CMAKE_SOURCE_DIR}/original)
        set_tests_properties(car_kit_migrate PROPERTIES TIMEOUT 300)
        add_test(NAME stock_outside_band_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/stock_outside_band_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(stock_outside_band_game PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        add_test(NAME car_export_kits COMMAND sh ${CMAKE_SOURCE_DIR}/tests/car_export_kits.sh $<TARGET_FILE:car_export_kits> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data $<TARGET_FILE:tnfs-studio>)
        set_tests_properties(car_export_kits PROPERTIES TIMEOUT 300)
        if(TARGET tnfs-track-editor)   # a build without the editor (TNFS_EDITOR=OFF) has no such target to name
            add_test(NAME migration_acceptance COMMAND sh ${CMAKE_SOURCE_DIR}/tests/migration_acceptance.sh $<TARGET_FILE:tnfs-track-editor> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data - "" $<TARGET_FILE:car_export_kits>)
            set_tests_properties(migration_acceptance PROPERTIES TIMEOUT 300)
        endif()
    endif()
    # port: the job pool and the row splitter of the render bands
    # port: the primitives' recording and its replay by bands
    add_executable(test_raster_record tests/test_raster_record.c game/viewer/modern_road.c game/sys/bands.c game/sys/band_index.c
                   ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_include_directories(test_raster_record PRIVATE game)
    target_link_libraries(test_raster_record PRIVATE tnfs_game SDL3::SDL3)
    target_compile_options(test_raster_record PRIVATE ${TNFS_WARNINGS})
    add_test(NAME raster_record COMMAND test_raster_record)
    add_executable(test_bands tests/test_bands.c game/sys/bands.c game/sys/band_index.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_bands PRIVATE tnfs_game SDL3::SDL3)
    target_compile_options(test_bands PRIVATE ${TNFS_WARNINGS})
    add_test(NAME bands COMMAND test_bands)
    add_executable(test_tgv_wide tests/test_tgv_wide.c game/frontend/tgv_wide.c)
    target_include_directories(test_tgv_wide PRIVATE game)
    target_link_libraries(test_tgv_wide PRIVATE tnfs_game)
    target_compile_options(test_tgv_wide PRIVATE ${TNFS_WARNINGS})
    add_test(NAME tgv_wide COMMAND test_tgv_wide)
    add_executable(test_video_wide tests/input_swallow_stub.c tests/test_video_wide.c game/sys/video.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_video_wide PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_video_wide PRIVATE m)
    endif()
    target_compile_options(test_video_wide PRIVATE ${TNFS_WARNINGS})
    add_test(NAME video_wide COMMAND test_video_wide)
    # Lunar Springs' bank made from the CD and kept in the cache (dep59 L4): resource_load_art needs the platform's files
    # the added cars' names over their cards in the CD's font (text.c draws into video.c's buffer)
    add_executable(test_added_card_name tests/input_swallow_stub.c tests/test_added_card_name.c game/sys/text.c game/sys/video.c ${TNFS_SDL3_PLATFORM}
                   game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_added_card_name PRIVATE tnfs_game SDL3::SDL3)
    target_compile_options(test_added_card_name PRIVATE ${TNFS_WARNINGS})
    target_compile_definitions(test_added_card_name PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME added_card_name COMMAND test_added_card_name)
    # the foot's red words with no light rim (text_draw_smooth_no_rim), on a canvas of the test's own in place of video.c's buffer
    add_executable(test_text_no_rim tests/input_swallow_stub.c tests/test_text_no_rim.c game/sys/text.c ${TNFS_SDL3_PLATFORM}
                   game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_text_no_rim PRIVATE tnfs_game SDL3::SDL3)
    target_compile_options(test_text_no_rim PRIVATE ${TNFS_WARNINGS})
    target_compile_definitions(test_text_no_rim PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME text_no_rim COMMAND test_text_no_rim)
    # a row of the port's own sub-menus: the soft shadow of the CD's rows, and no cut from the row below
    add_executable(test_own_row_text tests/input_swallow_stub.c tests/test_own_row_text.c game/frontend/own_row_text.c game/sys/text.c ${TNFS_SDL3_PLATFORM}
                   game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_include_directories(test_own_row_text PRIVATE game .)
    target_link_libraries(test_own_row_text PRIVATE tnfs_game SDL3::SDL3)
    target_compile_options(test_own_row_text PRIVATE ${TNFS_WARNINGS})
    target_compile_definitions(test_own_row_text PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME own_row_text COMMAND test_own_row_text)
    # our credits pages' lines cast the CD's soft shadow (credits_pages_draw.c), on a canvas of the test's own
    add_executable(test_credits_soft tests/input_swallow_stub.c tests/test_credits_soft.c game/frontend/credits_pages_draw.c game/frontend/ui_kit.c game/sys/text.c ${TNFS_SDL3_PLATFORM}
                   game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_include_directories(test_credits_soft PRIVATE game .)
    target_link_libraries(test_credits_soft PRIVATE tnfs_game SDL3::SDL3)
    target_compile_options(test_credits_soft PRIVATE ${TNFS_WARNINGS})
    target_compile_definitions(test_credits_soft PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME credits_soft COMMAND test_credits_soft)
    # whether the text styles were built from a palette (a card drawn before its fade builds them from its own)
    add_executable(test_text_styles_match tests/input_swallow_stub.c tests/test_text_styles_match.c game/sys/text.c ${TNFS_SDL3_PLATFORM}
                   game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_text_styles_match PRIVATE tnfs_game SDL3::SDL3)
    target_compile_options(test_text_styles_match PRIVATE ${TNFS_WARNINGS})
    add_test(NAME text_styles_match COMMAND test_text_styles_match)
    # the menus' labels: coverage blended over the picture (text_label.c draws through text.c)
    add_executable(test_text_label tests/input_swallow_stub.c tests/test_text_label.c game/sys/text_label.c game/sys/text.c game/sys/video.c ${TNFS_SDL3_PLATFORM}
                   game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_text_label PRIVATE tnfs_game SDL3::SDL3)
    target_compile_options(test_text_label PRIVATE ${TNFS_WARNINGS})
    add_test(NAME text_label COMMAND test_text_label)
    # no text cut to one bit outside the kit (dep59 point 27); stdlib python only
    find_package(Python3 COMPONENTS Interpreter)
    if(Python3_FOUND)
        add_test(NAME text_binarized_lint COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_SOURCE_DIR}/tools/text_binarized_lint.py ${CMAKE_SOURCE_DIR})
        add_test(NAME unsequenced_size_lint COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_SOURCE_DIR}/tools/unsequenced_size_lint.py ${CMAKE_SOURCE_DIR})   # f(read(&n), n): the order is the compiler's
        # README.md: the announcement wording (never the claims the notes forbid; the per-mode, network, palette and Lunar Springs lines are there); stdlib python only
        add_test(NAME readme_wording COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_SOURCE_DIR}/tests/readme_wording.py ${CMAKE_SOURCE_DIR})
        if(UNIX AND NOT APPLE)   # port (Linux): the user folder follows XDG_DATA_HOME and --user, asked of the program itself; stdlib python only
            add_test(NAME linux_user_dirs COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_SOURCE_DIR}/tests/linux_user_dirs.py $<TARGET_FILE:tnfs>)
            set_tests_properties(linux_user_dirs PROPERTIES TIMEOUT 300)
        endif()
        # the shipped light files' tunnels without lamps are dark at night at all four times, and open road is no tunnel; stdlib python only
        add_test(NAME track_light_unlit COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_SOURCE_DIR}/tests/track_light_unlit.py ${CMAKE_SOURCE_DIR})
        # tools/light_photo.sh: the 2x2 sheet and the arguments, no game and no CD data; stdlib python only
        add_test(NAME light_photo_sheet COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_SOURCE_DIR}/tests/light_photo_check.py ${CMAKE_SOURCE_DIR})
        if(WIN32)   # it runs tools/light_photo.sh (a developer's script, with a fake game binary of its own): not part of the Windows version
            set_tests_properties(light_photo_sheet PROPERTIES DISABLED TRUE)
        endif()
    endif()
    add_executable(test_setup_choice tests/input_swallow_stub.c tests/test_setup_choice.c game/sys/text.c game/sys/text_label.c game/sys/video.c ${TNFS_SDL3_PLATFORM}
                   game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_setup_choice PRIVATE tnfs_game SDL3::SDL3)
    target_compile_options(test_setup_choice PRIVATE ${TNFS_WARNINGS})
    target_compile_definitions(test_setup_choice PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME setup_choice COMMAND test_setup_choice)
    add_executable(test_lunar_art_glue tests/test_lunar_art_glue.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_lunar_art_glue PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_lunar_art_glue PRIVATE m)
    endif()
    target_compile_options(test_lunar_art_glue PRIVATE ${TNFS_WARNINGS})
    target_compile_definitions(test_lunar_art_glue PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}" TNFS_BINARY_DIR="${CMAKE_BINARY_DIR}")
    add_test(NAME lunar_art_glue COMMAND test_lunar_art_glue)
    add_executable(test_platform_mods tests/test_platform_mods.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_platform_mods PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_platform_mods PRIVATE m)
    endif()
    target_compile_options(test_platform_mods PRIVATE ${TNFS_WARNINGS})
    add_test(NAME platform_mods COMMAND test_platform_mods)
    add_executable(test_config_persist tests/test_config_persist.c game/frontend/config.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_include_directories(test_config_persist PRIVATE game .)
    target_link_libraries(test_config_persist PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_config_persist PRIVATE m)
    endif()
    target_compile_options(test_config_persist PRIVATE ${TNFS_WARNINGS})
    add_test(NAME config_persist COMMAND test_config_persist)
    add_executable(test_checker tests/test_checker.c)
    target_link_libraries(test_checker PRIVATE tnfs_game)
    target_compile_options(test_checker PRIVATE ${TNFS_WARNINGS})
    add_test(NAME checker COMMAND test_checker)
    add_executable(test_ghost tests/test_ghost.c)
    target_include_directories(test_ghost PRIVATE game)
    target_link_libraries(test_ghost PRIVATE tnfs_game)
    target_compile_options(test_ghost PRIVATE ${TNFS_WARNINGS})
    add_test(NAME ghost COMMAND test_ghost)
    add_executable(test_mod_set tests/test_mod_set.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_mod_set PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_mod_set PRIVATE m)
    endif()
    target_compile_options(test_mod_set PRIVATE ${TNFS_WARNINGS})
    add_test(NAME mod_set COMMAND test_mod_set)
    add_executable(test_race_records_merge tests/test_race_records_merge.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_race_records_merge PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_race_records_merge PRIVATE m)
    endif()
    target_compile_options(test_race_records_merge PRIVATE ${TNFS_WARNINGS})
    add_test(NAME race_records_merge COMMAND test_race_records_merge)
    add_executable(test_edition_file tests/test_edition_file.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_edition_file PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_edition_file PRIVATE m)
    endif()
    target_compile_options(test_edition_file PRIVATE ${TNFS_WARNINGS})
    add_test(NAME edition_file COMMAND test_edition_file)
    add_executable(test_tournament_file tests/test_tournament_file.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_tournament_file PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_tournament_file PRIVATE m)
    endif()
    target_compile_options(test_tournament_file PRIVATE ${TNFS_WARNINGS})
    add_test(NAME tournament_file COMMAND test_tournament_file)
    add_executable(test_tournament_progress tests/test_tournament_progress.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_tournament_progress PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_tournament_progress PRIVATE m)
    endif()
    target_compile_options(test_tournament_progress PRIVATE ${TNFS_WARNINGS})
    add_test(NAME tournament_progress COMMAND test_tournament_progress)
    add_executable(test_tournament_pick tests/test_tournament_pick.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_tournament_pick PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_tournament_pick PRIVATE m)
    endif()
    target_compile_options(test_tournament_pick PRIVATE ${TNFS_WARNINGS})
    add_test(NAME tournament_pick COMMAND test_tournament_pick)
    add_executable(test_central_tournament tests/test_central_tournament.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_central_tournament PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_central_tournament PRIVATE m)
    endif()
    target_compile_options(test_central_tournament PRIVATE ${TNFS_WARNINGS})
    target_compile_definitions(test_central_tournament PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    add_test(NAME central_tournament COMMAND test_central_tournament)
    add_executable(test_choice_box tests/test_choice_box.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_choice_box PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_choice_box PRIVATE m)
    endif()
    target_compile_options(test_choice_box PRIVATE ${TNFS_WARNINGS})
    add_test(NAME choice_box COMMAND test_choice_box)
    add_executable(test_tournament_cup tests/test_tournament_cup.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_tournament_cup PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_tournament_cup PRIVATE m)
    endif()
    target_compile_options(test_tournament_cup PRIVATE ${TNFS_WARNINGS})
    add_test(NAME tournament_cup COMMAND test_tournament_cup)
    add_executable(test_edition_rules tests/test_edition_rules.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_edition_rules PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_edition_rules PRIVATE m)
    endif()
    target_compile_options(test_edition_rules PRIVATE ${TNFS_WARNINGS})
    add_test(NAME edition_rules COMMAND test_edition_rules)
    add_executable(test_live_edition tests/test_live_edition.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_live_edition PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_live_edition PRIVATE m)
    endif()
    target_compile_options(test_live_edition PRIVATE ${TNFS_WARNINGS})
    add_test(NAME live_edition COMMAND test_live_edition)
    add_executable(test_edition_store tests/test_edition_store.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_edition_store PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_edition_store PRIVATE m)
    endif()
    target_compile_options(test_edition_store PRIVATE ${TNFS_WARNINGS})
    add_test(NAME edition_store COMMAND test_edition_store)
    add_executable(test_tournament_store tests/test_tournament_store.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_tournament_store PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_tournament_store PRIVATE m)
    endif()
    target_compile_options(test_tournament_store PRIVATE ${TNFS_WARNINGS})
    add_test(NAME tournament_store COMMAND test_tournament_store)
    add_executable(test_cup_card tests/input_swallow_stub.c tests/test_cup_card.c game/frontend/ea_lib.c game/sys/text.c game/sys/video.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_cup_card PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_cup_card PRIVATE m)
    endif()
    target_compile_options(test_cup_card PRIVATE ${TNFS_WARNINGS})
    add_test(NAME cup_card COMMAND test_cup_card)
    if(TNFS_LAUNCHER)
        add_executable(test_editions_model tests/test_editions_model.c launcher/editions_model.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
        target_include_directories(test_editions_model PRIVATE ${CMAKE_SOURCE_DIR})
        target_link_libraries(test_editions_model PRIVATE tnfs_game SDL3::SDL3)
        if(UNIX AND NOT APPLE)
            target_link_libraries(test_editions_model PRIVATE m)
        endif()
        target_compile_options(test_editions_model PRIVATE ${TNFS_WARNINGS})
        add_test(NAME editions_model COMMAND test_editions_model)
        add_executable(test_tournaments_model tests/test_tournaments_model.c launcher/tournaments_model.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
        target_include_directories(test_tournaments_model PRIVATE ${CMAKE_SOURCE_DIR} "${CMAKE_BINARY_DIR}/generated")
        target_link_libraries(test_tournaments_model PRIVATE tnfs_game SDL3::SDL3)
        if(UNIX AND NOT APPLE)
            target_link_libraries(test_tournaments_model PRIVATE m)
        endif()
        target_compile_options(test_tournaments_model PRIVATE ${TNFS_WARNINGS})
        add_test(NAME tournaments_model COMMAND test_tournaments_model)
        # the Manager's Catalogue page without its window (launcher/catalogue_model.c), under the download tests' server
        add_executable(test_catalogue_model tests/test_catalogue_model.c launcher/catalogue_model.c launcher/catalogue_get.c ${TNFS_SDL3_PLATFORM}
            game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
        target_include_directories(test_catalogue_model PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/launcher ${CMAKE_SOURCE_DIR}/game/sys)
        target_link_libraries(test_catalogue_model PRIVATE tnfs_game SDL3::SDL3)
        if(UNIX AND NOT APPLE)
            target_link_libraries(test_catalogue_model PRIVATE m)
        endif()
        target_compile_options(test_catalogue_model PRIVATE ${TNFS_WARNINGS})
        target_compile_definitions(test_catalogue_model PRIVATE TNFS_CATALOGUE_TEST=1)
        find_package(Python3 COMPONENTS Interpreter)
        if(Python3_FOUND)
            add_test(NAME catalogue_model COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/catalogue_get.py $<TARGET_FILE:test_catalogue_model>)
        endif()
    endif()
    add_executable(test_run_mode tests/test_run_mode.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_run_mode PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_run_mode PRIVATE m)
    endif()
    target_compile_options(test_run_mode PRIVATE ${TNFS_WARNINGS})
    add_test(NAME run_mode COMMAND test_run_mode)
    add_executable(test_game_mode_choices tests/test_game_mode_choices.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_game_mode_choices PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_game_mode_choices PRIVATE m)
    endif()
    target_compile_options(test_game_mode_choices PRIVATE ${TNFS_WARNINGS})
    add_test(NAME game_mode_choices COMMAND test_game_mode_choices)
    add_executable(test_link_banner tests/test_link_banner.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_link_banner PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_link_banner PRIVATE m)
    endif()
    target_compile_options(test_link_banner PRIVATE ${TNFS_WARNINGS})
    add_test(NAME link_banner COMMAND test_link_banner)
    add_executable(test_mod_store tests/test_mod_store.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_mod_store PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_mod_store PRIVATE m)
    endif()
    target_compile_options(test_mod_store PRIVATE ${TNFS_WARNINGS})
    add_test(NAME mod_store COMMAND test_mod_store $<TARGET_FILE:tnfs>)
    if(NOT WIN32 AND NOT EMSCRIPTEN)
        add_test(NAME check_mod COMMAND sh ${CMAKE_SOURCE_DIR}/tests/check_mod.sh $<TARGET_FILE:tnfs> ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/core/formats/cd_files.c)   # --check-mod, what the catalogue's intake runs
        add_test(NAME engine_sound COMMAND sh ${CMAKE_SOURCE_DIR}/tests/engine_sound.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${Python3_EXECUTABLE})   # --engine-sound, what Studio's Listen plays
        set_tests_properties(engine_sound PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)
    endif()
    add_test(NAME mods_format COMMAND tnfs --user ${CMAKE_BINARY_DIR}/mods_format_user --mods-format)   # what Studio and a launcher ask a game binary
    set_tests_properties(mods_format PROPERTIES PASS_REGULAR_EXPRESSION "(^|\n)1 2\n" TIMEOUT 60)
    add_executable(test_car_pieces tests/test_car_pieces.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_car_pieces PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_car_pieces PRIVATE m)
    endif()
    target_compile_definitions(test_car_pieces PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_options(test_car_pieces PRIVATE ${TNFS_WARNINGS})
    add_test(NAME car_pieces COMMAND test_car_pieces)
    add_executable(test_car_pipes_of tests/test_car_pipes_of.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_car_pipes_of PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX)
        target_link_libraries(test_car_pipes_of PRIVATE m)
    endif()
    target_compile_definitions(test_car_pipes_of PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_options(test_car_pipes_of PRIVATE ${TNFS_WARNINGS})
    add_test(NAME car_pipes_of COMMAND test_car_pipes_of)
    add_executable(test_car_popup_of tests/test_car_popup_of.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_car_popup_of PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX)
        target_link_libraries(test_car_popup_of PRIVATE m)
    endif()
    target_compile_definitions(test_car_popup_of PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_options(test_car_popup_of PRIVATE ${TNFS_WARNINGS})
    add_test(NAME car_popup_of COMMAND test_car_popup_of)
    set_tests_properties(car_popup_of PROPERTIES SKIP_RETURN_CODE 77)
    # port (dep59 step 5): the added tracks from the mod folders in effect, on copies of the CD's City 1 and 2 (skipped without the CD)
    add_executable(test_track_pieces tests/test_track_pieces.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_track_pieces PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_track_pieces PRIVATE m)
    endif()
    target_compile_definitions(test_track_pieces PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_compile_options(test_track_pieces PRIVATE ${TNFS_WARNINGS})
    add_test(NAME track_pieces COMMAND test_track_pieces)
    # port (dep59 step 3): an added car's skin and colour in the race, on synthetic files (reads them through the platform)
    add_executable(test_drive_skin tests/test_drive_skin.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_drive_skin PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_drive_skin PRIVATE m)
    endif()
    target_compile_options(test_drive_skin PRIVATE ${TNFS_WARNINGS})
    add_test(NAME drive_skin COMMAND test_drive_skin)
    # port (dep59 car editor, 1a): the paint code's output pinned on a synthetic car file and masks (no game data: runs in CI)
    add_executable(test_paint_golden tests/test_paint_golden.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_paint_golden PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_paint_golden PRIVATE m)
    endif()
    target_compile_options(test_paint_golden PRIVATE ${TNFS_WARNINGS})
    add_test(NAME paint_golden COMMAND test_paint_golden)
    add_executable(test_platform_cfg_cache tests/test_platform_cfg_cache.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_platform_cfg_cache PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_platform_cfg_cache PRIVATE m)
    endif()
    target_compile_options(test_platform_cfg_cache PRIVATE ${TNFS_WARNINGS})
    add_test(NAME platform_cfg_cache COMMAND test_platform_cfg_cache)
    add_executable(test_platform_user_subfolders tests/test_platform_user_subfolders.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_platform_user_subfolders PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_platform_user_subfolders PRIVATE m)
    endif()
    target_compile_options(test_platform_user_subfolders PRIVATE ${TNFS_WARNINGS})
    add_test(NAME platform_user_subfolders COMMAND test_platform_user_subfolders)
    add_executable(test_drive_audio_reopen tests/test_drive_audio_reopen.c game/viewer/drive_audio.c game/viewer/drive_audio_dump.c game/viewer/drive_audio_music.c)
    target_include_directories(test_drive_audio_reopen PRIVATE game)
    target_link_libraries(test_drive_audio_reopen PRIVATE tnfs_game)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_drive_audio_reopen PRIVATE m)
    endif()
    target_compile_options(test_drive_audio_reopen PRIVATE ${TNFS_WARNINGS})
    add_test(NAME drive_audio_reopen COMMAND test_drive_audio_reopen)
    add_executable(test_drive_audio_weather_mute tests/test_drive_audio_weather_mute.c game/viewer/drive_audio.c game/viewer/drive_audio_dump.c game/viewer/drive_audio_music.c)
    target_include_directories(test_drive_audio_weather_mute PRIVATE game)
    target_link_libraries(test_drive_audio_weather_mute PRIVATE tnfs_game)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_drive_audio_weather_mute PRIVATE m)
    endif()
    target_compile_options(test_drive_audio_weather_mute PRIVATE ${TNFS_WARNINGS})
    add_test(NAME drive_audio_weather_mute COMMAND test_drive_audio_weather_mute)
    add_executable(test_drive_audio_shift tests/test_drive_audio_shift.c game/viewer/drive_audio.c game/viewer/drive_audio_dump.c game/viewer/drive_audio_music.c)
    target_include_directories(test_drive_audio_shift PRIVATE game)
    target_link_libraries(test_drive_audio_shift PRIVATE tnfs_game)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_drive_audio_shift PRIVATE m)
    endif()
    target_compile_options(test_drive_audio_shift PRIVATE ${TNFS_WARNINGS})
    add_test(NAME drive_audio_shift COMMAND test_drive_audio_shift)
    add_executable(test_platform_keys tests/test_platform_keys.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_platform_keys PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_platform_keys PRIVATE m)
    endif()
    target_compile_options(test_platform_keys PRIVATE ${TNFS_WARNINGS})
    add_test(NAME platform_keys COMMAND test_platform_keys)
    # port: the names TNFS_INPUT_SCRIPT's key table understands, so a page walk can be scripted by keyboard
    add_executable(test_script_keys tests/test_script_keys.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_script_keys PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_script_keys PRIVATE m)
    endif()
    target_compile_options(test_script_keys PRIVATE ${TNFS_WARNINGS})
    add_test(NAME script_keys COMMAND test_script_keys)
    # port: a long TNFS_INPUT_SCRIPT is taken whole, and one past the limits (steps, bytes) is a bad item in the log, not a tail dropped without a word
    add_executable(test_script_many tests/test_script_many.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_script_many PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_script_many PRIVATE m)
    endif()
    target_compile_options(test_script_many PRIVATE ${TNFS_WARNINGS})
    add_test(NAME script_many COMMAND test_script_many)
    add_test(NAME script_many_steps COMMAND test_script_many steps)
    add_test(NAME script_many_bytes COMMAND test_script_many bytes)
    # port: the page keys on the keyboard path: a scripted PGDN is the PageDown (0x5100) input_get_key reports,
    # and only while the page keys are on. The input layer is in the executable, not in tnfs_game, so its source
    # is built into the test.
    add_executable(test_input_page_keys tests/test_input_page_keys.c game/sys/input.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_input_page_keys PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_input_page_keys PRIVATE m)
    endif()
    target_compile_options(test_input_page_keys PRIVATE ${TNFS_WARNINGS})
    add_test(NAME input_page_keys COMMAND test_input_page_keys)
    # port: a key a screen or movie ended on is not read again by the screen that comes next (Escape out of the showcase's video took the showcase with it)
    add_executable(test_input_swallow tests/test_input_swallow.c game/sys/input.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_input_swallow PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_input_swallow PRIVATE m)
    endif()
    target_compile_options(test_input_swallow PRIVATE ${TNFS_WARNINGS})
    add_test(NAME input_swallow COMMAND test_input_swallow)

    add_executable(test_input_tap_once tests/test_input_tap_once.c game/sys/input.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_input_tap_once PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_input_tap_once PRIVATE m)
    endif()
    target_compile_options(test_input_tap_once PRIVATE ${TNFS_WARNINGS})
    add_test(NAME input_tap_once COMMAND test_input_tap_once)
    # port: the same scripted key twice stays two presses on a slow screen (car_card_menus_steps on a loaded runner)
    add_executable(test_script_repeat tests/test_script_repeat.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_script_repeat PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_script_repeat PRIVATE m)
    endif()
    target_compile_options(test_script_repeat PRIVATE ${TNFS_WARNINGS})
    add_test(NAME script_repeat COMMAND test_script_repeat)
    set_tests_properties(script_repeat PROPERTIES TIMEOUT 60)
    # port: a reader that looks late (the HUD's frame, after the sim's steps spent the latch of a scripted press) still finds the press once (hud_cycle_walk under ASan)
    add_executable(test_script_key_hold tests/test_script_key_hold.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_script_key_hold PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_script_key_hold PRIVATE m)
    endif()
    target_compile_options(test_script_key_hold PRIVATE ${TNFS_WARNINGS})
    add_test(NAME script_key_hold COMMAND test_script_key_hold)
    set_tests_properties(script_key_hold PROPERTIES TIMEOUT 60)
    # port: TNFS_INPUT_SETTLE_CAP_MS sets how long a scripted click waits on a screen that never stills
    add_executable(test_script_settle_cap tests/test_script_settle_cap.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_script_settle_cap PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_script_settle_cap PRIVATE m)
    endif()
    target_compile_options(test_script_settle_cap PRIVATE ${TNFS_WARNINGS})
    add_test(NAME script_settle_cap COMMAND test_script_settle_cap)
    set_tests_properties(script_settle_cap PROPERTIES TIMEOUT 60)
    # port: a script key written ms:KEY:N is held N ms, whichever step it is (esc_held_fade holds an Escape that is not its last key)
    add_executable(test_script_key_hold_each tests/test_script_key_hold_each.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_script_key_hold_each PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_script_key_hold_each PRIVATE m)
    endif()
    target_compile_options(test_script_key_hold_each PRIVATE ${TNFS_WARNINGS})
    add_test(NAME script_key_hold_each COMMAND test_script_key_hold_each)
    set_tests_properties(script_key_hold_each PROPERTIES TIMEOUT 60)
    # port: a second scripted key only when the screen did not answer the first (a race's results on a slow machine)
    add_executable(test_script_else tests/test_script_else.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_script_else PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_script_else PRIVATE m)
    endif()
    target_compile_options(test_script_else PRIVATE ${TNFS_WARNINGS})
    foreach(screen once twice four)
        add_test(NAME script_else_${screen} COMMAND test_script_else ${screen})
        set_tests_properties(script_else_${screen} PROPERTIES TIMEOUT 60)
    endforeach()
    add_executable(test_platform_text_input tests/test_platform_text_input.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_platform_text_input PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_platform_text_input PRIVATE m)
    endif()
    target_compile_options(test_platform_text_input PRIVATE ${TNFS_WARNINGS})
    add_test(NAME platform_text_input COMMAND test_platform_text_input)
    add_executable(test_platform_drop tests/test_platform_drop.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_platform_drop PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_platform_drop PRIVATE m)
    endif()
    target_compile_options(test_platform_drop PRIVATE ${TNFS_WARNINGS})
    add_test(NAME platform_drop COMMAND test_platform_drop)
    add_executable(test_platform_cursor tests/test_platform_cursor.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_platform_cursor PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_platform_cursor PRIVATE m)
    endif()
    target_compile_options(test_platform_cursor PRIVATE ${TNFS_WARNINGS})
    add_test(NAME platform_cursor COMMAND test_platform_cursor)
    add_executable(test_platform_mouse_tap tests/test_platform_mouse_tap.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_platform_mouse_tap PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_platform_mouse_tap PRIVATE m)
    endif()
    target_compile_options(test_platform_mouse_tap PRIVATE ${TNFS_WARNINGS})
    add_test(NAME platform_mouse_tap COMMAND test_platform_mouse_tap)
    add_executable(test_pointer_tap tests/test_pointer_tap.c game/sys/input.c game/sys/pointer.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)   # a tap at the menus' read rate (input_pump twice a turn, one read)
    target_link_libraries(test_pointer_tap PRIVATE tnfs_game SDL3::SDL3)
    target_compile_options(test_pointer_tap PRIVATE ${TNFS_WARNINGS})
    add_test(NAME pointer_tap COMMAND test_pointer_tap)
    set_tests_properties(pointer_tap PROPERTIES TIMEOUT 60)
    add_executable(test_pointer_follow tests/test_pointer_follow.c game/sys/input.c game/sys/pointer.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)   # the pointer moves while a screen's loop is held
    target_link_libraries(test_pointer_follow PRIVATE tnfs_game SDL3::SDL3)
    target_compile_options(test_pointer_follow PRIVATE ${TNFS_WARNINGS})
    add_test(NAME pointer_follow COMMAND test_pointer_follow)
    set_tests_properties(pointer_follow PROPERTIES TIMEOUT 60)
    add_executable(test_platform_handheld tests/test_platform_handheld.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)   # a handheld opens the game full screen
    target_link_libraries(test_platform_handheld PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_platform_handheld PRIVATE m)
    endif()
    target_compile_options(test_platform_handheld PRIVATE ${TNFS_WARNINGS})
    add_test(NAME platform_handheld COMMAND test_platform_handheld)
    add_executable(test_drive_chat tests/test_drive_chat.c game/viewer/drive_chat.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)   # the pause menu's chat is typed
    target_link_libraries(test_drive_chat PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_drive_chat PRIVATE m)
    endif()
    target_compile_options(test_drive_chat PRIVATE ${TNFS_WARNINGS})
    add_test(NAME drive_chat COMMAND test_drive_chat)
    set_tests_properties(drive_chat PROPERTIES TIMEOUT 60)
    if(NOT WIN32)   # SIGTERM during the start-up ends the game, with no Exit question
        add_executable(test_sigterm_early tests/test_sigterm_early.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
        target_link_libraries(test_sigterm_early PRIVATE tnfs_game SDL3::SDL3)
        if(UNIX AND NOT APPLE)
            target_link_libraries(test_sigterm_early PRIVATE m)
        endif()
        target_compile_options(test_sigterm_early PRIVATE ${TNFS_WARNINGS})
        add_test(NAME sigterm_early COMMAND test_sigterm_early)
        set_tests_properties(sigterm_early PROPERTIES TIMEOUT 60)
    endif()
    add_executable(test_platform_display tests/test_platform_display.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_platform_display PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_platform_display PRIVATE m)
    endif()
    target_compile_options(test_platform_display PRIVATE ${TNFS_WARNINGS})
    add_test(NAME platform_display COMMAND test_platform_display)
    # the test includes platform_sdl3.c and platform_present_sdl3.c (to reach the renderer and the pacing); the rest of the platform is linked
    add_executable(test_platform_present tests/test_platform_present.c game/platform/sdl3/platform_audio_sdl3.c game/platform/sdl3/platform_input_sdl3.c
                   game/platform/sdl3/platform_mods_sdl3.c game/platform/sdl3/platform_user_sdl3.c game/platform/sdl3/data_folder.c game/platform/sdl3/platform_pool_sdl3.c game/platform/sdl3/platform_priority_sdl3.c game/platform/priority_policy.c
                   game/platform/sdl3/platform_drop_sdl3.c game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c game/platform/window_fit.c game/platform/os_info.c game/platform/fullscreen_key.c game/platform/vsync_plan.c game/platform/frame_stats.c)
    target_link_libraries(test_platform_present PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_platform_present PRIVATE m)
    endif()
    target_compile_options(test_platform_present PRIVATE ${TNFS_WARNINGS})
    add_test(NAME platform_present COMMAND test_platform_present)
    add_executable(test_reference_mod tests/test_reference_mod.c ${TNFS_SDL3_PLATFORM} game/platform/sdl3/pad_keys.c game/platform/sdl3/input_script.c)
    target_link_libraries(test_reference_mod PRIVATE tnfs_game SDL3::SDL3)
    if(UNIX AND NOT APPLE)
        target_link_libraries(test_reference_mod PRIVATE m)
    endif()
    target_compile_options(test_reference_mod PRIVATE ${TNFS_WARNINGS})
    if(EXISTS "${CMAKE_SOURCE_DIR}/original/SIMDATA")
        add_test(NAME reference_mod COMMAND sh ${CMAKE_SOURCE_DIR}/tests/reference_mod.sh $<TARGET_FILE:tnfs> $<TARGET_FILE:tnfs-studio>
                 ${CMAKE_SOURCE_DIR}/original $<TARGET_FILE:test_reference_mod>)
    endif()
    file(GLOB TNFS_PBS_FILES "${CMAKE_SOURCE_DIR}/original/SIMDATA/CARSPECS/*.PBS"
        "${CMAKE_SOURCE_DIR}/original/SIMDATA/CARSPECS/*.pbs")
    if(TNFS_PBS_FILES)
        add_test(NAME pbs_cd COMMAND test_pbs ${TNFS_PBS_FILES})
    endif()
    file(GLOB TNFS_PDN_FILES "${CMAKE_SOURCE_DIR}/original/SIMDATA/CARFAMS/*.PDN"
        "${CMAKE_SOURCE_DIR}/original/SIMDATA/CARFAMS/*.pdn")
    if(TNFS_PDN_FILES)
        add_test(NAME pdn_cd COMMAND test_pdn ${TNFS_PDN_FILES})
        add_test(NAME car_ai_cd COMMAND test_car_ai ${TNFS_PDN_FILES})
    endif()
    file(GLOB TNFS_BNK_FILES "${CMAKE_SOURCE_DIR}/original/SIMDATA/SOUNDBNK/*.BNK"
        "${CMAKE_SOURCE_DIR}/original/SIMDATA/SOUNDBNK/*.bnk")
    if(TNFS_BNK_FILES)
        add_test(NAME bnk_cd COMMAND test_bnk ${TNFS_BNK_FILES})
        add_test(NAME bnk_exchange_cd COMMAND test_bnk_exchange ${TNFS_BNK_FILES})
    endif()

    file(GLOB TNFS_TRI_FILES "${CMAKE_SOURCE_DIR}/original/SIMDATA/MISC/*.TRI"
        "${CMAKE_SOURCE_DIR}/original/SIMDATA/MISC/*.tri")
    if(TNFS_TRI_FILES)
        add_test(NAME tri_cd COMMAND test_tri ${TNFS_TRI_FILES})
        add_test(NAME tri_write_cd COMMAND test_tri_write ${TNFS_TRI_FILES})
        add_test(NAME tri_reverse_cd COMMAND test_tri_reverse ${TNFS_TRI_FILES})
        add_test(NAME tri_exchange_cd COMMAND test_tri_exchange ${TNFS_TRI_FILES})
        add_test(NAME track_gen_cd COMMAND test_track_gen ${TNFS_TRI_FILES})
        add_test(NAME track_turned_cd COMMAND test_track_turned ${TNFS_TRI_FILES})
        file(GLOB TNFS_INFO_FILES "${CMAKE_SOURCE_DIR}/original/SIMDATA/MISC/*INFO" "${CMAKE_SOURCE_DIR}/original/SIMDATA/MISC/*Info")
        if(TNFS_INFO_FILES)
            add_test(NAME track_template_cd COMMAND test_track_template ${TNFS_INFO_FILES})
        endif()
        add_test(NAME track_frame_cd COMMAND test_track_frame ${TNFS_TRI_FILES})
        add_executable(test_track tests/test_track.c)
        target_link_libraries(test_track PRIVATE tnfs_game)
        target_compile_options(test_track PRIVATE ${TNFS_WARNINGS})
        add_test(NAME track COMMAND test_track "${CMAKE_SOURCE_DIR}/original/SIMDATA")
        add_executable(test_drive tests/test_drive.c)
        target_link_libraries(test_drive PRIVATE tnfs_game)
        target_compile_options(test_drive PRIVATE ${TNFS_WARNINGS})
        add_test(NAME drive COMMAND test_drive "${CMAKE_SOURCE_DIR}/original/SIMDATA")
        add_executable(test_lunar_jump tests/test_lunar_jump.c)
        target_link_libraries(test_lunar_jump PRIVATE tnfs_game)
        target_compile_options(test_lunar_jump PRIVATE ${TNFS_WARNINGS})
        add_test(NAME lunar_jump COMMAND test_lunar_jump "${CMAKE_SOURCE_DIR}/original/SIMDATA")
        set_tests_properties(lunar_jump PROPERTIES SKIP_RETURN_CODE 77)   # no TR5 or car specs: Skipped, not Passed
        add_executable(test_lunar_rival tests/test_lunar_rival.c)
        target_link_libraries(test_lunar_rival PRIVATE tnfs_game)
        target_compile_options(test_lunar_rival PRIVATE ${TNFS_WARNINGS})
        add_test(NAME lunar_rival COMMAND test_lunar_rival "${CMAKE_SOURCE_DIR}/original/SIMDATA")
        add_executable(test_lunar_crash tests/test_lunar_crash.c)
        target_link_libraries(test_lunar_crash PRIVATE tnfs_game)
        target_compile_options(test_lunar_crash PRIVATE ${TNFS_WARNINGS})
        add_test(NAME lunar_crash COMMAND test_lunar_crash "${CMAKE_SOURCE_DIR}/original/SIMDATA")
        set_tests_properties(lunar_crash PROPERTIES SKIP_RETURN_CODE 77)   # no TR5 or car specs: Skipped, not Passed
        add_executable(test_traffic_more tests/test_traffic_more.c)
        target_link_libraries(test_traffic_more PRIVATE tnfs_game)
        target_compile_options(test_traffic_more PRIVATE ${TNFS_WARNINGS})
        add_test(NAME traffic_more COMMAND test_traffic_more "${CMAKE_SOURCE_DIR}/original/SIMDATA")
        set_tests_properties(traffic_more PROPERTIES SKIP_RETURN_CODE 77)   # no AL1 or car specs: Skipped, not Passed
        add_executable(test_traffic_ring tests/test_traffic_ring.c)
        target_link_libraries(test_traffic_ring PRIVATE tnfs_game)
        target_compile_options(test_traffic_ring PRIVATE ${TNFS_WARNINGS})
        add_test(NAME traffic_ring COMMAND test_traffic_ring "${CMAKE_SOURCE_DIR}/original/SIMDATA")
        set_tests_properties(traffic_ring PROPERTIES SKIP_RETURN_CODE 77)   # no TR1 or car specs: Skipped, not Passed
        add_executable(test_follow_behind_rows tests/test_follow_behind_rows.c game/viewer/follow_behind.c game/viewer/follow_arm.c)
        target_include_directories(test_follow_behind_rows PRIVATE game .)
        target_link_libraries(test_follow_behind_rows PRIVATE tnfs_game)
        target_compile_options(test_follow_behind_rows PRIVATE ${TNFS_WARNINGS})
        add_test(NAME follow_behind_rows COMMAND test_follow_behind_rows "${CMAKE_SOURCE_DIR}/original/SIMDATA")
        add_executable(test_live_full_detail tests/test_live_full_detail.c)   # port (live view): every node's row drawn, whatever the distance
        target_include_directories(test_live_full_detail PRIVATE game .)
        target_link_libraries(test_live_full_detail PRIVATE tnfs_game)
        target_compile_options(test_live_full_detail PRIVATE ${TNFS_WARNINGS})
        add_test(NAME live_full_detail COMMAND test_live_full_detail "${CMAKE_SOURCE_DIR}/original/SIMDATA")
        set_tests_properties(live_full_detail PROPERTIES SKIP_RETURN_CODE 77)
        add_executable(test_view_pick_id tests/test_view_pick_id.c game/viewer/view_pick.c game/viewer/follow_behind.c game/viewer/follow_arm.c)
        target_include_directories(test_view_pick_id PRIVATE game .)
        target_link_libraries(test_view_pick_id PRIVATE tnfs_game)
        target_compile_options(test_view_pick_id PRIVATE ${TNFS_WARNINGS})
        add_test(NAME view_pick_id COMMAND test_view_pick_id "${CMAKE_SOURCE_DIR}/original/SIMDATA")
        add_executable(test_mirror_scene_rows tests/test_mirror_scene_rows.c)
        target_include_directories(test_mirror_scene_rows PRIVATE game .)
        target_link_libraries(test_mirror_scene_rows PRIVATE tnfs_game)
        target_compile_options(test_mirror_scene_rows PRIVATE ${TNFS_WARNINGS})
        add_test(NAME mirror_scene_rows COMMAND test_mirror_scene_rows)
        add_executable(test_race tests/test_race.c)
        target_link_libraries(test_race PRIVATE tnfs_game)
        target_compile_options(test_race PRIVATE ${TNFS_WARNINGS})
        add_test(NAME race COMMAND test_race "${CMAKE_SOURCE_DIR}/original/SIMDATA")
        add_executable(test_reverse_h2h_grid tests/test_reverse_h2h_grid.c)
        target_link_libraries(test_reverse_h2h_grid PRIVATE tnfs_game)
        target_compile_options(test_reverse_h2h_grid PRIVATE ${TNFS_WARNINGS})
        add_test(NAME reverse_h2h_grid COMMAND test_reverse_h2h_grid "${CMAKE_SOURCE_DIR}/original/SIMDATA")
        add_executable(test_added_lines tests/test_added_lines.c)
        target_link_libraries(test_added_lines PRIVATE tnfs_game)
        target_compile_options(test_added_lines PRIVATE ${TNFS_WARNINGS})
        add_test(NAME added_lines COMMAND test_added_lines "${CMAKE_SOURCE_DIR}/original/SIMDATA")
        add_executable(test_added_sky tests/test_added_sky.c game/viewer/track_sky.c)   # its platform_read_file is the test's own
        target_link_libraries(test_added_sky PRIVATE tnfs_game)
        target_compile_options(test_added_sky PRIVATE ${TNFS_WARNINGS})
        add_test(NAME added_sky COMMAND test_added_sky "${CMAKE_SOURCE_DIR}/original/SIMDATA")
        add_executable(test_replay_cheats_sim tests/test_replay_cheats_sim.c)
        target_link_libraries(test_replay_cheats_sim PRIVATE tnfs_game)
        target_compile_options(test_replay_cheats_sim PRIVATE ${TNFS_WARNINGS})
        add_test(NAME replay_cheats_sim COMMAND test_replay_cheats_sim "${CMAKE_SOURCE_DIR}/original/SIMDATA")
        add_executable(test_replay_nitro_sim tests/test_replay_nitro_sim.c)
        target_link_libraries(test_replay_nitro_sim PRIVATE tnfs_game)
        target_compile_options(test_replay_nitro_sim PRIVATE ${TNFS_WARNINGS})
        add_test(NAME replay_nitro_sim COMMAND test_replay_nitro_sim "${CMAKE_SOURCE_DIR}/original/SIMDATA")
        # the link race's cars (tests/support/link_car.h): test_net_link_sim's scenarios with the race sim's files, kept out of its map
        if(TARGET tnfs_link_sim)
            add_executable(test_net_link_car tests/test_net_link_sim.c tests/support/link_car.c)
            target_compile_definitions(test_net_link_car PRIVATE LINK_SIM_CAR)
            target_link_libraries(test_net_link_car PRIVATE tnfs_link_sim)
            target_compile_options(test_net_link_car PRIVATE ${TNFS_WARNINGS})
            add_test(NAME net_link_car COMMAND test_net_link_car "${CMAKE_SOURCE_DIR}/original/SIMDATA")
        endif()
        add_executable(test_race_sound_trace tests/test_race_sound_trace.c)
        target_link_libraries(test_race_sound_trace PRIVATE tnfs_game)
        target_compile_options(test_race_sound_trace PRIVATE ${TNFS_WARNINGS})
        add_test(NAME race_sound_trace COMMAND test_race_sound_trace "${CMAKE_SOURCE_DIR}/original/SIMDATA")
        add_executable(test_keyboard_race_sim tests/test_keyboard_race_sim.c)
        target_link_libraries(test_keyboard_race_sim PRIVATE tnfs_game)
        target_compile_options(test_keyboard_race_sim PRIVATE ${TNFS_WARNINGS})
        add_test(NAME keyboard_race_sim COMMAND test_keyboard_race_sim "${CMAKE_SOURCE_DIR}/original/SIMDATA")
        add_executable(test_chase_steady tests/test_chase_steady.c)
        target_link_libraries(test_chase_steady PRIVATE tnfs_game)
        target_compile_options(test_chase_steady PRIVATE ${TNFS_WARNINGS})
        add_test(NAME chase_steady COMMAND test_chase_steady "${CMAKE_SOURCE_DIR}/original/SIMDATA")
        add_executable(test_tv_classic tests/test_tv_classic.c game/viewer/drive_tv.c)
        target_include_directories(test_tv_classic PRIVATE game .)
        target_link_libraries(test_tv_classic PRIVATE tnfs_game)
        target_compile_options(test_tv_classic PRIVATE ${TNFS_WARNINGS})
        add_test(NAME tv_classic COMMAND test_tv_classic "${CMAKE_SOURCE_DIR}/original/SIMDATA")
        add_executable(test_handbrake_lamps tests/test_handbrake_lamps.c)
        target_link_libraries(test_handbrake_lamps PRIVATE tnfs_game)
        target_compile_options(test_handbrake_lamps PRIVATE ${TNFS_WARNINGS})
        add_test(NAME handbrake_lamps COMMAND test_handbrake_lamps "${CMAKE_SOURCE_DIR}/original/SIMDATA")
        add_executable(test_wheel_brake_lamps tests/test_wheel_brake_lamps.c)
        target_link_libraries(test_wheel_brake_lamps PRIVATE tnfs_game)
        target_compile_options(test_wheel_brake_lamps PRIVATE ${TNFS_WARNINGS})
        add_test(NAME wheel_brake_lamps COMMAND test_wheel_brake_lamps "${CMAKE_SOURCE_DIR}/original/SIMDATA")
        add_executable(test_tv_listener tests/test_tv_listener.c)
        target_link_libraries(test_tv_listener PRIVATE tnfs_game)
        target_compile_options(test_tv_listener PRIVATE ${TNFS_WARNINGS})
        add_test(NAME tv_listener COMMAND test_tv_listener)
        add_executable(test_race_tyre_sound tests/test_race_tyre_sound.c)
        target_link_libraries(test_race_tyre_sound PRIVATE tnfs_game)
        target_compile_options(test_race_tyre_sound PRIVATE ${TNFS_WARNINGS})
        add_test(NAME race_tyre_sound COMMAND test_race_tyre_sound "${CMAKE_SOURCE_DIR}/original/SIMDATA")
        add_executable(test_gear_click tests/test_gear_click.c game/viewer/drive_audio.c game/viewer/drive_audio_dump.c game/viewer/drive_audio_music.c)
        target_include_directories(test_gear_click PRIVATE game)
        target_link_libraries(test_gear_click PRIVATE tnfs_game)
        if(UNIX AND NOT APPLE)
            target_link_libraries(test_gear_click PRIVATE m)
        endif()
        target_compile_options(test_gear_click PRIVATE ${TNFS_WARNINGS})
        add_test(NAME gear_click COMMAND test_gear_click "${CMAKE_SOURCE_DIR}/original" "${CMAKE_BINARY_DIR}/test_gear_click.wav")
    endif()

    # python3 by its name, never by a path: ctest looks it up in the PATH it runs with (nix develop's has Pillow). A path kept in CMakeCache.txt stayed on a python without Pillow
    # after the flake gained it, and 8 tests were skipped; tests/skip_codes.py checks the Pillow tests. find_program only says whether there is a python3 at all
    unset(TNFS_PYTHON3 CACHE)   # the entry older build folders keep
    find_program(TNFS_HAS_PYTHON3 python3)
    if(TNFS_HAS_PYTHON3)
        set(TNFS_PYTHON3 python3)   # the PSD mask tool's lamp colours (skips itself when Pillow is missing)
        add_test(NAME car_mask_class_table COMMAND ${TNFS_PYTHON3} "${CMAKE_SOURCE_DIR}/tests/test_car_mask_class_table.py")
        add_test(NAME track_mask_no_marks COMMAND ${TNFS_PYTHON3} "${CMAKE_SOURCE_DIR}/tests/test_track_mask_no_marks.py")
        add_test(NAME car_mask_psd COMMAND ${TNFS_PYTHON3} "${CMAKE_SOURCE_DIR}/tests/test_car_mask_psd.py")
        add_test(NAME masks_status COMMAND ${TNFS_PYTHON3} -I "${CMAKE_SOURCE_DIR}/tests/test_masks_status.py")   # tools/masks_status.py: what is left of the original masks and dashes
        add_test(NAME track_mask_psd COMMAND ${TNFS_PYTHON3} "${CMAKE_SOURCE_DIR}/tests/test_track_mask_psd.py")
        if(EXISTS "${CMAKE_SOURCE_DIR}/original/SIMDATA" AND TARGET track_mask_draft)   # starting PSDs of TR2, TR5, TR7 from the game's files
            add_test(NAME track_starter_psds COMMAND ${TNFS_PYTHON3} "${CMAKE_SOURCE_DIR}/tests/test_track_starter_psds.py" $<TARGET_FILE:track_mask_draft> "${CMAKE_SOURCE_DIR}/original")
            set_tests_properties(track_starter_psds PROPERTIES SKIP_RETURN_CODE 77)
        endif()
        add_test(NAME dash_mask_psd COMMAND ${TNFS_PYTHON3} "${CMAKE_SOURCE_DIR}/tests/test_dash_mask_psd.py")
        add_test(NAME dash_psd_update COMMAND ${TNFS_PYTHON3} "${CMAKE_SOURCE_DIR}/tests/test_dash_psd_update.py")
        if(EXISTS "${CMAKE_SOURCE_DIR}/original/SIMDATA" AND TARGET tnfs)   # the fixture part runs anywhere; the real dashes need the game's files
            add_test(NAME dash_color_draft COMMAND sh ${CMAKE_SOURCE_DIR}/tests/dash_color_draft.sh ${TNFS_PYTHON3} ${CMAKE_SOURCE_DIR}/tools/dash_color_draft.py $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original ${CMAKE_SOURCE_DIR}/data/dash_masks)
        else()
            add_test(NAME dash_color_draft COMMAND sh ${CMAKE_SOURCE_DIR}/tests/dash_color_draft.sh ${TNFS_PYTHON3} ${CMAKE_SOURCE_DIR}/tools/dash_color_draft.py)
        endif()
        set_tests_properties(dash_color_draft PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
        add_test(NAME frame_pick COMMAND ${TNFS_PYTHON3} -I "${CMAKE_SOURCE_DIR}/tests/test_frame_pick.py")
        add_test(NAME dash_wide_art COMMAND ${TNFS_PYTHON3} -I "${CMAKE_SOURCE_DIR}/tests/test_dash_wide_art.py")   # tools/dash_wide_art.py: a generated dash picture into the wide dash art
        add_test(NAME free_udp_ports COMMAND ${TNFS_PYTHON3} -I "${CMAKE_SOURCE_DIR}/tests/test_free_udp_ports.py")   # the free block of ports a link test takes (tools/free_udp_ports.py)
        add_test(NAME spirited_logo COMMAND ${TNFS_PYTHON3} "${CMAKE_SOURCE_DIR}/tests/test_spirited_logo.py")
        add_test(NAME spirited_icon COMMAND ${TNFS_PYTHON3} "${CMAKE_SOURCE_DIR}/tests/test_spirited_icon.py")
        set_tests_properties(track_mask_no_marks car_mask_psd track_mask_psd dash_mask_psd dash_psd_update spirited_logo spirited_icon
                             PROPERTIES SKIP_RETURN_CODE 77)   # no Pillow or rsvg-convert: ctest says Skipped, not Passed
        add_test(NAME profile_tables COMMAND ${TNFS_PYTHON3} -I "${CMAKE_SOURCE_DIR}/tests/profile_tables.py" "${CMAKE_SOURCE_DIR}")
        add_test(NAME profile_tables_sabotage COMMAND ${TNFS_PYTHON3} -I "${CMAKE_SOURCE_DIR}/tests/profile_tables.py" "${CMAKE_SOURCE_DIR}" --sabotage)
    endif()

    file(GLOB_RECURSE TNFS_MODEL_FILES
        "${CMAKE_SOURCE_DIR}/original/SIMDATA/*.FAM" "${CMAKE_SOURCE_DIR}/original/SIMDATA/*.fam"
        "${CMAKE_SOURCE_DIR}/original/SIMDATA/*.CFM" "${CMAKE_SOURCE_DIR}/original/SIMDATA/*.cfm")
    if(TNFS_MODEL_FILES)
        add_executable(test_models tests/test_models.c)
        target_link_libraries(test_models PRIVATE tnfs_game)
        target_compile_options(test_models PRIVATE ${TNFS_WARNINGS})
        add_test(NAME models COMMAND test_models ${TNFS_MODEL_FILES})
    endif()



    add_executable(psx_sky_dump tools/psx_sky_dump.c)
    target_link_libraries(psx_sky_dump PRIVATE tnfs_game)
    target_compile_options(psx_sky_dump PRIVATE ${TNFS_WARNINGS})
    add_executable(psx_ratio_dump tools/psx_ratio_dump.c)
    target_link_libraries(psx_ratio_dump PRIVATE tnfs_game)
    target_compile_options(psx_ratio_dump PRIVATE ${TNFS_WARNINGS})
    add_executable(psx_light_mae tools/psx_light_mae.c)
    target_link_libraries(psx_light_mae PRIVATE tnfs_game)
    target_compile_options(psx_light_mae PRIVATE ${TNFS_WARNINGS})
    add_executable(psx_light_synth_lgt tools/psx_light_synth_lgt.c)
    target_link_libraries(psx_light_synth_lgt PRIVATE tnfs_game)
    target_compile_options(psx_light_synth_lgt PRIVATE ${TNFS_WARNINGS})
    add_executable(psx_light_fit tools/psx_light_fit.c)
    target_link_libraries(psx_light_fit PRIVATE tnfs_game)
    target_compile_options(psx_light_fit PRIVATE ${TNFS_WARNINGS})
    add_executable(sky_glow tools/sky_glow.c)
    target_link_libraries(sky_glow PRIVATE tnfs_game)
    target_compile_options(sky_glow PRIVATE ${TNFS_WARNINGS})

    # the exe-comparison probes (probe_*.c, quad_draw, flat_draw, palette_match_run): each runs a ported function on the cases it is sent, to compare
    # with the exe's own; built only when asked for (-DTNFS_PROBES=ON), from a checkout of their sources, which are not in this repository (-DTNFS_WORKSHOP=DIR or the TNFS_WORKSHOP variable)
    if(TNFS_PROBES)
        set(TNFS_WORKSHOP "" CACHE PATH "The checkout the probes' sources are in (its tools/); empty: the TNFS_WORKSHOP environment variable")
        set(TNFS_PROBE_WORKSHOP "${TNFS_WORKSHOP}")
        if(TNFS_PROBE_WORKSHOP STREQUAL "")
            set(TNFS_PROBE_WORKSHOP "$ENV{TNFS_WORKSHOP}")
        endif()
        set(TNFS_PROBE_TOOLS "${TNFS_PROBE_WORKSHOP}/tools")
        if(TNFS_PROBE_WORKSHOP STREQUAL "" OR NOT EXISTS "${TNFS_PROBE_TOOLS}/probe_frontend.c")
            message(FATAL_ERROR "TNFS_PROBES=ON needs a checkout with the probes' sources: pass -DTNFS_WORKSHOP=DIR "
                                "or set the TNFS_WORKSHOP environment variable to a directory whose tools/ holds probe_frontend.c "
                                "(now: '${TNFS_PROBE_WORKSHOP}')")
        endif()
        add_executable(probe_3d ${TNFS_PROBE_TOOLS}/probe_3d.c)
        target_link_libraries(probe_3d PRIVATE tnfs_game)
        target_compile_options(probe_3d PRIVATE ${TNFS_WARNINGS})
        add_executable(probe_object3d ${TNFS_PROBE_TOOLS}/probe_object3d.c)
        target_link_libraries(probe_object3d PRIVATE tnfs_game)
        target_compile_options(probe_object3d PRIVATE ${TNFS_WARNINGS})
        add_executable(probe_math ${TNFS_PROBE_TOOLS}/probe_math.c)
        target_link_libraries(probe_math PRIVATE tnfs_game)
        add_executable(probe_frontend ${TNFS_PROBE_TOOLS}/probe_frontend.c)
        target_link_libraries(probe_frontend PRIVATE tnfs_game)
        target_compile_options(probe_frontend PRIVATE ${TNFS_WARNINGS})
        add_executable(probe_input ${TNFS_PROBE_TOOLS}/probe_input.c ${TNFS_PROBE_TOOLS}/probe_race_menu.c ${TNFS_PROBE_TOOLS}/probe_race_net.c ${TNFS_PROBE_TOOLS}/probe_race_session.c
            ${TNFS_PROBE_TOOLS}/probe_transport.c ${TNFS_PROBE_TOOLS}/probe_packet_open.c ${TNFS_PROBE_TOOLS}/probe_net_request.c
            ${TNFS_PROBE_TOOLS}/probe_net_service.c ${TNFS_PROBE_TOOLS}/probe_net_serve.c ${TNFS_PROBE_TOOLS}/probe_net_link.c
            ${TNFS_PROBE_TOOLS}/probe_net_pktdata.c)
        target_link_libraries(probe_input PRIVATE tnfs_game)
        target_compile_options(probe_input PRIVATE ${TNFS_WARNINGS})
        add_executable(probe_needle ${TNFS_PROBE_TOOLS}/probe_needle.c)
        target_link_libraries(probe_needle PRIVATE tnfs_game)
        target_compile_options(probe_needle PRIVATE ${TNFS_WARNINGS})
        add_executable(probe_movie ${TNFS_PROBE_TOOLS}/probe_movie.c)
        target_link_libraries(probe_movie PRIVATE tnfs_game)
        target_compile_options(probe_movie PRIVATE ${TNFS_WARNINGS})
        add_executable(probe_palette ${TNFS_PROBE_TOOLS}/probe_palette.c)
        add_executable(probe_config ${TNFS_PROBE_TOOLS}/probe_config.c)
        target_link_libraries(probe_config PRIVATE tnfs_game)
        target_compile_options(probe_config PRIVATE ${TNFS_WARNINGS})
        target_link_libraries(probe_palette PRIVATE tnfs_game)
        target_compile_options(probe_palette PRIVATE ${TNFS_WARNINGS})
        add_executable(probe_dash ${TNFS_PROBE_TOOLS}/probe_dash.c)
        target_link_libraries(probe_dash PRIVATE tnfs_game)
        target_compile_options(probe_dash PRIVATE ${TNFS_WARNINGS})
        add_executable(probe_car ${TNFS_PROBE_TOOLS}/probe_car.c)
        target_link_libraries(probe_car PRIVATE tnfs_game)
        target_compile_options(probe_car PRIVATE ${TNFS_WARNINGS})
        add_executable(quad_draw ${TNFS_PROBE_TOOLS}/quad_draw.c)   # the port's side of the rasteriser's and the palette's comparisons
        target_link_libraries(quad_draw PRIVATE tnfs_game)
        target_compile_options(quad_draw PRIVATE ${TNFS_WARNINGS})
        add_executable(flat_draw ${TNFS_PROBE_TOOLS}/flat_draw.c)
        target_link_libraries(flat_draw PRIVATE tnfs_game)
        target_compile_options(flat_draw PRIVATE ${TNFS_WARNINGS})
        add_executable(palette_match_run ${TNFS_PROBE_TOOLS}/palette_match_run.c)
        target_link_libraries(palette_match_run PRIVATE tnfs_game)
        target_compile_options(palette_match_run PRIVATE ${TNFS_WARNINGS})
    endif()

    add_executable(qfs_unpack tools/qfs_unpack.c)
    target_link_libraries(qfs_unpack PRIVATE tnfs_core)
    target_compile_options(qfs_unpack PRIVATE ${TNFS_WARNINGS})
endif()

# port: no test writes to the player's own folder (the log, the settings, a replay): each one gets a scratch pref dir (platform_user_dir: TNFS_PREF_DIR),
# set for every test at the end of this file (a test registered after this point was left out of the loop that used to be here)
if(NOT EMSCRIPTEN)
    # a --data folder with a different NFS_WIN.EXE: the reason is shown in a message box, then the game stops (issue #7)
    if(NOT TNFS_RELEASE)
        add_test(NAME exe_problem_box COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DWORK=${CMAKE_BINARY_DIR}/exe_problem_box -P ${CMAKE_SOURCE_DIR}/tests/exe_problem_box.cmake)
        set_tests_properties(exe_problem_box PROPERTIES TIMEOUT 60)
    endif()
    # --user keeps every user file in its folder and touches nothing in the pref dir, the log included, even a run that stops for want of game data; --mods holds none of them (the old <mods>/user/ moves once)
    add_test(NAME pref_isolation COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DWORK=${CMAKE_BINARY_DIR}/pref_isolation -P ${CMAKE_SOURCE_DIR}/tests/pref_isolation.cmake)
    set_tests_properties(pref_isolation PROPERTIES TIMEOUT 60)
    # the first start's counter at the wizard: once its start box has been seen, never before nor with the switch Off (the dry run of a development build: nothing goes out)
    if(NOT TNFS_RELEASE)
        add_test(NAME stats_funnel_wizard COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/stats_funnel_wizard -DPART=wizard -P ${CMAKE_SOURCE_DIR}/tests/stats_funnel.cmake)
        set_tests_properties(stats_funnel_wizard PROPERTIES TIMEOUT 200)
        # SIGTERM at the first start's box and chooser ends the game
        if(NOT WIN32)
            add_test(NAME first_run_sigterm COMMAND sh ${CMAKE_SOURCE_DIR}/tests/first_run_sigterm.sh $<TARGET_FILE:tnfs>)
            set_tests_properties(first_run_sigterm PROPERTIES TIMEOUT 200)
        endif()
    endif()
    # a development build run from the repository with no --data takes ./original (tools/golden_frames.sh runs so)
    if(NOT TNFS_RELEASE AND EXISTS "${CMAKE_SOURCE_DIR}/original/NFS_WIN.EXE")
        add_test(NAME dev_data_default COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/dev_data_default -P ${CMAKE_SOURCE_DIR}/tests/dev_data_default.cmake)
        set_tests_properties(dev_data_default PROPERTIES TIMEOUT 120)
        # the anonymous counters of a "release" version run with --mods: the flag in the --user folder, nothing in the pref dir, nothing when Off
        add_test(NAME stats_mods_isolation COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/stats_mods_isolation -P ${CMAKE_SOURCE_DIR}/tests/stats_mods_isolation.cmake)
        set_tests_properties(stats_mods_isolation PROPERTIES TIMEOUT 180)
        # data_ready: each time the data is the player's own copy, not with --data nor original/
        add_test(NAME stats_funnel_data COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/stats_funnel_data -DPART=data -P ${CMAKE_SOURCE_DIR}/tests/stats_funnel.cmake)
        set_tests_properties(stats_funnel_data PROPERTIES TIMEOUT 200)
        # the bumper view at night in rain with the headlights: the same frame each run, no sanitizer error (the tunnel flags read after being freed)
        add_test(NAME rain_night_headlights COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/rain_night_headlights -P ${CMAKE_SOURCE_DIR}/tests/rain_night_headlights.cmake)
        set_tests_properties(rain_night_headlights PROPERTIES TIMEOUT 400 PROCESSORS 4)
        # the top row after a change of view as the start lights go out: the redraw's labels reach the strip (no green left under the numbers)
        add_test(NAME hud_lights_view_change COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/hud_lights_view_change -P ${CMAKE_SOURCE_DIR}/tests/hud_lights_view_change.cmake)
        set_tests_properties(hud_lights_view_change PROPERTIES TIMEOUT 400 PROCESSORS 2)   # its two drives run side by side
        # the strip behind the start lights stays black with the police flash's palette entries set aside (the Diablo's black is among the free ones)
        add_test(NAME hud_lights_strip COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/hud_lights_strip -P ${CMAKE_SOURCE_DIR}/tests/hud_lights_strip.cmake)
        set_tests_properties(hud_lights_strip PROPERTIES TIMEOUT 400)
        # the menus' music still playing in Control Central: the front end's bank freed on the way stops its own voices, not the music's stream
        add_test(NAME menu_music_kept COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/menu_music_kept -P ${CMAKE_SOURCE_DIR}/tests/menu_music_kept.cmake)
        # the window's close asks the game's Exit question; No keeps the game, Yes leaves by the normal exit
        add_test(NAME window_close_asks COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/window_close_asks -P ${CMAKE_SOURCE_DIR}/tests/window_close_asks.cmake)
        set_tests_properties(window_close_asks PROPERTIES TIMEOUT 400)
        # SIGTERM (kill, logout, shutdown) leaves cleanly with no Exit question; Windows has no such signal (the handler is POSIX only, platform_input_sdl3.c)
        if(NOT WIN32)
            add_test(NAME sigterm_closes_clean COMMAND sh ${CMAKE_SOURCE_DIR}/tests/sigterm_closes_clean.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original)
            set_tests_properties(sigterm_closes_clean PROPERTIES TIMEOUT 400 SKIP_RETURN_CODE 77)
        endif()
        add_test(NAME audio_slider_pointer COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/audio_slider_pointer -P ${CMAKE_SOURCE_DIR}/tests/audio_slider_pointer.cmake)
        add_test(NAME audio_slider_focus COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/audio_slider_focus -P ${CMAKE_SOURCE_DIR}/tests/audio_slider_focus.cmake)
        add_test(NAME audio_slider_stall COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/audio_slider_stall -P ${CMAKE_SOURCE_DIR}/tests/audio_slider_stall.cmake)
        add_test(NAME audio_slider_taps COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/audio_slider_taps -P ${CMAKE_SOURCE_DIR}/tests/audio_slider_taps.cmake)
        # dep65: Restomod's switches kept as the player's choice through Options and Lost Vegas, and the card saying what each track runs
        # a race of a tournament of our own from the menus, its conditions, its results screens and its progress file
        add_test(NAME tournament_cup_race COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/tournament_cup_race -P ${CMAKE_SOURCE_DIR}/tests/tournament_cup_race.cmake)
        add_test(NAME tournament_cup_laps COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/tournament_cup_laps -DLAPS_FILE=1 -P ${CMAKE_SOURCE_DIR}/tests/tournament_cup_race.cmake)
        add_test(NAME tournament_cup_clear COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/tournament_cup_clear -DLAPS_FILE=1 -DEFFECTS_OFF=1 -P ${CMAKE_SOURCE_DIR}/tests/tournament_cup_race.cmake)
        add_test(NAME tournament_cup_lit COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/tournament_cup_lit -DLAPS_FILE=1 -DEFFECTS_OFF=2 -P ${CMAKE_SOURCE_DIR}/tests/tournament_cup_race.cmake)
        # one in progress and one over: what the card says, and the question before it starts again
        add_test(NAME tournament_restart COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/tournament_restart -P ${CMAKE_SOURCE_DIR}/tests/tournament_restart.cmake)
        add_test(NAME tournament_again COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/tournament_again -DFINISHED=1 -P ${CMAKE_SOURCE_DIR}/tests/tournament_restart.cmake)
        add_test(NAME series_stop COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/series_stop -P ${CMAKE_SOURCE_DIR}/tests/series_stop.cmake)
        add_test(NAME tournament_auto COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/tournament_auto -P ${CMAKE_SOURCE_DIR}/tests/tournament_auto.cmake)
        add_test(NAME series_load_save COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/series_load_save -P ${CMAKE_SOURCE_DIR}/tests/series_load_save.cmake)
        add_test(NAME variant_choice_kept COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/variant_choice_kept -P ${CMAKE_SOURCE_DIR}/tests/variant_choice_kept.cmake)
        # the soft shadow with the light off: a car row drawn with no light loaded (car_soft_shadow is its own switch)
        add_test(NAME shadow_without_light COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/shadow_without_light -P ${CMAKE_SOURCE_DIR}/tests/shadow_without_light.cmake)
        set_tests_properties(shadow_without_light PROPERTIES TIMEOUT 120)
        # the day's frame through the plain present (drive_light_needs_split) is the one the split present makes, in a day tunnel too
        foreach(part a b c)
            add_test(NAME day_plain_present_${part} COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/day_plain_present_${part} -DPART=${part} -P ${CMAKE_SOURCE_DIR}/tests/day_plain_present.cmake)
            set_tests_properties(day_plain_present_${part} PROPERTIES TIMEOUT 600)
        endforeach()
        # the generated sky in a race: Restomod with a mask for the track
        add_test(NAME gen_sky_race COMMAND sh ${CMAKE_SOURCE_DIR}/tests/gen_sky_race.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/gen_sky_race sky)
        add_test(NAME gen_sky_race_sun COMMAND sh ${CMAKE_SOURCE_DIR}/tests/gen_sky_race.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/gen_sky_race_sun sun)
        add_test(NAME gen_sky_race_tracks COMMAND sh ${CMAKE_SOURCE_DIR}/tests/gen_sky_race.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/gen_sky_race_tracks tracks)
        # the new light engine's seam: asked for, it draws a race, with the old light's picture; never in Stock
        add_test(NAME light_engine COMMAND sh ${CMAKE_SOURCE_DIR}/tests/light_engine.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/light_engine)
        set_tests_properties(light_engine PROPERTIES TIMEOUT 300)
        # the light editor: saving the light file mid-race must not overrun the lines it draws
        add_test(NAME light_edit_reload COMMAND bash ${CMAKE_SOURCE_DIR}/tests/light_edit_reload.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/light_edit_reload)
        set_tests_properties(light_edit_reload PROPERTIES TIMEOUT 120)
        add_test(NAME light_edit_places COMMAND bash ${CMAKE_SOURCE_DIR}/tests/light_edit_places.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/light_edit_places)
        set_tests_properties(light_edit_places PROPERTIES TIMEOUT 240)
        add_test(NAME light_no_tunnel_lines COMMAND bash ${CMAKE_SOURCE_DIR}/tests/light_no_tunnel_lines.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/light_no_tunnel_lines)
        # tools/light_photo.sh on one CD track: a 1280x960 sheet, four different times of day (registered with the other tests that need original/)
        add_test(NAME light_photo_run COMMAND sh ${CMAKE_SOURCE_DIR}/tests/light_photo_run.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/light_photo_run)
        set_tests_properties(light_photo_run PROPERTIES TIMEOUT 300)
        add_test(NAME capture_like_menus COMMAND sh ${CMAKE_SOURCE_DIR}/tests/capture_like_menus.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/capture_like_menus)   # under the light effects a headless --drive has the menus' midday art
        set_tests_properties(capture_like_menus PROPERTIES TIMEOUT 300)
        add_test(NAME capture_preset_run COMMAND sh ${CMAKE_SOURCE_DIR}/tests/capture_preset_run.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/capture_preset_run)   # tools/capture_preset.sh: the one setup of a capture shown
        set_tests_properties(capture_preset_run PROPERTIES TIMEOUT 300)
        add_test(NAME no_hud_shot COMMAND sh ${CMAKE_SOURCE_DIR}/tests/no_hud_shot.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/no_hud_shot)   # TNFS_NO_HUD: the 3D alone outside the car, the dash view unchanged
        set_tests_properties(no_hud_shot PROPERTIES TIMEOUT 300)
        add_test(NAME clean_hud_shot COMMAND sh ${CMAKE_SOURCE_DIR}/tests/clean_hud_shot.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/clean_hud_shot)   # #417: the clear map and no rev counter in the chase view; Map and Dial as the default
        set_tests_properties(clean_hud_shot PROPERTIES TIMEOUT 300)
        add_test(NAME map_hide_frame COMMAND sh ${CMAKE_SOURCE_DIR}/tests/map_hide_frame.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/map_hide_frame)   # M hides the map: the frame of the key shows it where the layout puts it, at 21:9
        set_tests_properties(map_hide_frame PROPERTIES TIMEOUT 300)
        add_test(NAME tach_key_shot COMMAND sh ${CMAKE_SOURCE_DIR}/tests/tach_key_shot.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/tach_key_shot)   # Restomod's T hides and shows the chase view's rev counter
        set_tests_properties(tach_key_shot PROPERTIES TIMEOUT 300)
        add_test(NAME pedals_hud_shot COMMAND sh ${CMAKE_SOURCE_DIR}/tests/pedals_hud_shot.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/pedals_hud_shot)   # pedals_hud: the race's pedals and wheel readout, Restomod's only
        set_tests_properties(pedals_hud_shot PROPERTIES TIMEOUT 300)
        add_test(NAME warrior_mirror_hires COMMAND sh ${CMAKE_SOURCE_DIR}/tests/warrior_mirror_hires.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/warrior_mirror_hires)   # the Warrior's dash mirror at the render scale, not the 640 picture doubled (issue 57)
        set_tests_properties(warrior_mirror_hires PROPERTIES TIMEOUT 300)
        add_test(NAME mirror_night_fill_game COMMAND sh ${CMAKE_SOURCE_DIR}/tests/mirror_night_fill_game.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
        set_tests_properties(mirror_night_fill_game PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        if(TARGET test_editor_light_compare)
            add_test(NAME editor_light_compare_game COMMAND test_editor_light_compare ${CMAKE_SOURCE_DIR} $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original)   # the Track light comparison against the real game
            set_tests_properties(editor_light_compare_game PROPERTIES TIMEOUT 600)
        endif()
        if(TARGET test_editor_light_flow)
            add_test(NAME editor_light_flow_game COMMAND test_editor_light_flow ${CMAKE_SOURCE_DIR} $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original)   # the Track light loop against the real game: CY1 at night, a brightness line darkens the photo, Save, the same picture from the saved folder
            set_tests_properties(editor_light_flow_game PROPERTIES TIMEOUT 300)
        endif()
        # a replay plays with the conditions it was recorded with (a CD's demo: day and clear), not the settings'
        # (and the moon, its gravity and the gravel it had: replay extras)
        # (a case per test, so they run in parallel; each ends its replay with Esc and TNFS_REPLAY_EXIT=1)
        foreach(replay_case cd recorded extras extras_old mode_old mode_recorded mode_grip storm)
            add_test(NAME replay_conditions_${replay_case} COMMAND bash ${CMAKE_SOURCE_DIR}/tests/replay_conditions.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/replay_conditions ${replay_case})
            set_tests_properties(replay_conditions_${replay_case} PROPERTIES TIMEOUT 60)
        endforeach()
        # a replay keeps a wheel's fine steering beside its words: an older file plays as before, a fine block steers the car
        add_test(NAME replay_fine_flow COMMAND bash ${CMAKE_SOURCE_DIR}/tests/replay_fine.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/replay_fine)
        set_tests_properties(replay_fine_flow PROPERTIES TIMEOUT 400 SKIP_RETURN_CODE 77)
        # a race with More traffic keeps its added cars in its replay (Replay.rpx)
        add_test(NAME replay_more_flow COMMAND bash ${CMAKE_SOURCE_DIR}/tests/replay_more.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/replay_more)
        set_tests_properties(replay_more_flow PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        add_test(NAME replay_grid_flow COMMAND bash ${CMAKE_SOURCE_DIR}/tests/replay_more.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/replay_grid "${CMAKE_SOURCE_DIR}/original" grid)
        set_tests_properties(replay_grid_flow PROPERTIES TIMEOUT 1200 SKIP_RETURN_CODE 77)
        # a Restomod replay plays with the television cameras and the camera button goes round; the race watched is the same one
        add_test(NAME replay_tv_flow COMMAND bash ${CMAKE_SOURCE_DIR}/tests/replay_tv.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/replay_tv)
        set_tests_properties(replay_tv_flow PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        # a replay opened from the menus resizes the window only when the picture's shape changes (in and back), not at each reconfigure of the framebuffer
        foreach(resize_case stock_to_restomod same_shape)
            add_test(NAME replay_window_resizes_${resize_case} COMMAND bash ${CMAKE_SOURCE_DIR}/tests/replay_window_resizes.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/replay_window_resizes ${resize_case})
            set_tests_properties(replay_window_resizes_${resize_case} PROPERTIES TIMEOUT 300)
        endforeach()
        # port (replay bare): a double click on the picture hides the replay's controls and the pointer, another shows them
        add_test(NAME replay_bare_game COMMAND bash ${CMAKE_SOURCE_DIR}/tests/replay_bare.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/replay_bare)
        set_tests_properties(replay_bare_game PROPERTIES TIMEOUT 200)
        # port (replay_vhs): the tape changes a Restomod replay's picture, not its controls, the race or a Stock replay
        add_test(NAME replay_vhs_flow COMMAND sh ${CMAKE_SOURCE_DIR}/tests/replay_vhs.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR}/original)
        set_tests_properties(replay_vhs_flow PROPERTIES TIMEOUT 200 SKIP_RETURN_CODE 77)
        # port: on a wide screen the pointer of the replay's controls goes over the whole screen and is drawn where the mouse is
        add_test(NAME replay_pointer_wide COMMAND bash ${CMAKE_SOURCE_DIR}/tests/replay_pointer_wide.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/replay_pointer_wide)
        set_tests_properties(replay_pointer_wide PROPERTIES TIMEOUT 200)
        # port: the pointer of the Stock replay leaves no trail over the strip above the controls (#1254)
        add_test(NAME replay_pointer_stock COMMAND bash ${CMAKE_SOURCE_DIR}/tests/replay_pointer_stock.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/replay_pointer_stock)
        set_tests_properties(replay_pointer_stock PROPERTIES TIMEOUT 200)
        # port: the track screen's time of day tints the race's colours, as the original does (#1262)
        add_test(NAME time_of_day_tint COMMAND bash ${CMAKE_SOURCE_DIR}/tests/time_of_day_tint.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/time_of_day_tint)
        set_tests_properties(time_of_day_tint PROPERTIES TIMEOUT 200)
        # port: the pause menu's Replay starts the replay and it stays (the Esc that opened the menu does not close it)
        add_test(NAME pause_replay COMMAND bash ${CMAKE_SOURCE_DIR}/tests/pause_replay.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/pause_replay)
        set_tests_properties(pause_replay PROPERTIES TIMEOUT 200)
        # port: a paused Restomod replay is still (tyre smoke, rain)
        add_test(NAME replay_still COMMAND bash ${CMAKE_SOURCE_DIR}/tests/replay_still.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/replay_still)
        set_tests_properties(replay_still PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
        # port: the in-race menu and the option screens opened from it click (#1256)
        add_test(NAME pause_menu_sounds COMMAND bash ${CMAKE_SOURCE_DIR}/tests/pause_menu_sounds.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/pause_menu_sounds)
        set_tests_properties(pause_menu_sounds PROPERTIES TIMEOUT 200)
        # two races in one process (TNFS_DRIVE_THEN): the second track registers its own reflector masks, not the first's
        add_test(NAME two_tracks_reflectors COMMAND bash ${CMAKE_SOURCE_DIR}/tests/two_tracks_reflectors.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/two_tracks_reflectors)
        set_tests_properties(two_tracks_reflectors PROPERTIES TIMEOUT 300)
        add_test(NAME trail_frame_skip COMMAND bash ${CMAKE_SOURCE_DIR}/tests/trail_frame_skip.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/trail_frame_skip)
        set_tests_properties(trail_frame_skip PROPERTIES TIMEOUT 600)
        add_test(NAME wipers COMMAND bash ${CMAKE_SOURCE_DIR}/tests/wipers.sh $<TARGET_FILE:tnfs> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/wipers)
        set_tests_properties(wipers PROPERTIES TIMEOUT 400)
        # rain_lamps must change the frame of a masked car in rain and storm, and not in clear; an old port.cfg moves at the real startup
        add_test(NAME rain_lamps_masked COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/rain_lamps_masked -P ${CMAKE_SOURCE_DIR}/tests/rain_lamps_masked.cmake)
        set_tests_properties(rain_lamps_masked PROPERTIES TIMEOUT 400 PROCESSORS 4)
        add_test(NAME old_files_startup COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/old_files_startup -P ${CMAKE_SOURCE_DIR}/tests/old_files_startup.cmake)
        set_tests_properties(old_files_startup PROPERTIES TIMEOUT 200)
        add_test(NAME input_script_wait COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/input_script_wait -P ${CMAKE_SOURCE_DIR}/tests/input_script_wait.cmake)
        set_tests_properties(input_script_wait PROPERTIES TIMEOUT 150)
        add_test(NAME input_script_shot COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/input_script_shot -P ${CMAKE_SOURCE_DIR}/tests/input_script_shot.cmake)
        set_tests_properties(input_script_shot PROPERTIES TIMEOUT 150)
        add_test(NAME follow_car_settle COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/follow_car_settle -P ${CMAKE_SOURCE_DIR}/tests/follow_car_settle.cmake)
        set_tests_properties(follow_car_settle PROPERTIES TIMEOUT 250)
        add_test(NAME live_mode_switch_race COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/live_mode_switch_race -P ${CMAKE_SOURCE_DIR}/tests/live_mode_switch_race.cmake)
        set_tests_properties(live_mode_switch_race PROPERTIES TIMEOUT 450)
        add_test(NAME drive_keeps_settings COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/drive_keeps_settings -P ${CMAKE_SOURCE_DIR}/tests/drive_keeps_settings.cmake)
        set_tests_properties(drive_keeps_settings PROPERTIES TIMEOUT 450)
        add_test(NAME fullscreen_race COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/fullscreen_race -P ${CMAKE_SOURCE_DIR}/tests/fullscreen_race.cmake)
        set_tests_properties(fullscreen_race PROPERTIES TIMEOUT 400)
        add_test(NAME mods_live_switch_race COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/mods_live_switch_race -P ${CMAKE_SOURCE_DIR}/tests/mods_live_switch_race.cmake)
        set_tests_properties(mods_live_switch_race PROPERTIES TIMEOUT 550)
        add_test(NAME mods_stock_ignored COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/mods_stock_ignored -P ${CMAKE_SOURCE_DIR}/tests/mods_stock_ignored.cmake)
        set_tests_properties(mods_stock_ignored PROPERTIES TIMEOUT 150)
        add_test(NAME run_mode_flags COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/run_mode_flags -P ${CMAKE_SOURCE_DIR}/tests/run_mode_flags.cmake)
        set_tests_properties(run_mode_flags PROPERTIES TIMEOUT 300)
        add_test(NAME mods_user_notice COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/mods_user_notice -P ${CMAKE_SOURCE_DIR}/tests/mods_user_notice.cmake)
        set_tests_properties(mods_user_notice PROPERTIES TIMEOUT 300)
        foreach(name_press key=ENTER click=CLICK:320:240)   # a press a test, side by side: each sits through the title
            string(REPLACE "=" ";" name_press ${name_press})
            list(GET name_press 0 name)
            list(GET name_press 1 press)
            add_test(NAME boot_skip_chain_${name} COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -DREPO=${CMAKE_SOURCE_DIR} -DWORK=${CMAKE_BINARY_DIR}/boot_skip_chain_${name} -DPRESS=${press} -P ${CMAKE_SOURCE_DIR}/tests/boot_skip_chain.cmake)
            set_tests_properties(boot_skip_chain_${name} PROPERTIES TIMEOUT 360)
        endforeach()
    endif()
endif()

# the downloads are the game only: the workflows, the package script and the DMG check (hdiutil: skipped where there is none)
add_test(NAME package_game_only COMMAND sh ${CMAKE_SOURCE_DIR}/tests/package_game_only.sh ${CMAKE_SOURCE_DIR})
# alone (RUN_SERIAL): hdiutil's disk-image helpers starve beside other tests (2 s alone, 8-90 s among six on CI's 3-CPU Mac)
set_tests_properties(package_game_only PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
# recomplauncher.json: valid against RecompLauncher's pinned schema, carried by the Windows zip and the AppImage, named in their READMEs
add_test(NAME recomplauncher_json COMMAND sh ${CMAKE_SOURCE_DIR}/tests/recomplauncher_json.sh ${CMAKE_SOURCE_DIR})
set_tests_properties(recomplauncher_json PROPERTIES TIMEOUT 60)
add_test(NAME package_macos_zip COMMAND sh ${CMAKE_SOURCE_DIR}/tests/package_macos_zip.sh ${CMAKE_SOURCE_DIR})
set_tests_properties(package_macos_zip PROPERTIES TIMEOUT 60)
add_test(NAME package_macos_manager COMMAND sh ${CMAKE_SOURCE_DIR}/tests/package_macos_manager.sh ${CMAKE_SOURCE_DIR})
set_tests_properties(package_macos_manager PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)
add_test(NAME package_studio COMMAND sh ${CMAKE_SOURCE_DIR}/tests/package_studio.sh ${CMAKE_SOURCE_DIR})
set_tests_properties(package_studio PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)
add_test(NAME package_linux_handheld COMMAND sh ${CMAKE_SOURCE_DIR}/tests/package_linux_handheld.sh ${CMAKE_SOURCE_DIR})
set_tests_properties(package_linux_handheld PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)
add_test(NAME package_studio_windows COMMAND sh ${CMAKE_SOURCE_DIR}/tests/package_studio_windows.sh ${CMAKE_SOURCE_DIR})
set_tests_properties(package_studio_windows PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)
# the macOS release is signed with the Developer ID and notarized: the release workflow's steps, package_macos.sh's two signatures, notarize_macos.sh and the
# signing keychain with made-up Apple tools (no account, no network; plutil: the notarize part is skipped where there is none)
add_test(NAME macos_signing COMMAND sh ${CMAKE_SOURCE_DIR}/tests/macos_signing.sh ${CMAKE_SOURCE_DIR})
set_tests_properties(macos_signing PROPERTIES TIMEOUT 60)
# Build Test's catalogue option: the Manager with its hidden pages on, in a test package only
add_test(NAME build_test_catalogue COMMAND sh ${CMAKE_SOURCE_DIR}/tests/build_test_catalogue.sh ${CMAKE_SOURCE_DIR})
set_tests_properties(build_test_catalogue PROPERTIES TIMEOUT 60)
# a release tag names the version the source says (tools/check_tag_version.sh, the first step after the checkout of both release workflows)
add_test(NAME check_tag_version COMMAND sh ${CMAKE_SOURCE_DIR}/tests/check_tag_version.sh ${CMAKE_SOURCE_DIR})
set_tests_properties(check_tag_version PROPERTIES TIMEOUT 60)
# a release does not go out with the notes' draft markers (tools/check_release_notes.sh, the next step after the tag check)
add_test(NAME check_release_notes COMMAND sh ${CMAKE_SOURCE_DIR}/tests/check_release_notes.sh ${CMAKE_SOURCE_DIR})
set_tests_properties(check_release_notes PROPERTIES TIMEOUT 60)
# docs/modding.md's two lines (they were in studio_cli): a script that needs no build, so the docs label can run alone
add_test(NAME docs_modding COMMAND sh ${CMAKE_SOURCE_DIR}/tests/docs_modding.sh ${CMAKE_SOURCE_DIR})
set_tests_properties(docs_modding PROPERTIES TIMEOUT 60)
add_test(NAME exe_help COMMAND ${CMAKE_COMMAND} -DTNFS=$<TARGET_FILE:tnfs> -P ${CMAKE_SOURCE_DIR}/tests/exe_help.cmake)   # --help and -h: the usage, status 0
set_tests_properties(exe_help PROPERTIES TIMEOUT 200)
# the gate in CI (.github/workflows/gate.yml): its shards run every test once, and its data step fails clearly without its secrets
find_package(Python3 COMPONENTS Interpreter)
if(UNIX AND Python3_FOUND)
    add_test(NAME ci_shards COMMAND sh ${CMAKE_SOURCE_DIR}/tests/ci_shards.sh ${CMAKE_CTEST_COMMAND} ${CMAKE_BINARY_DIR} ${CMAKE_SOURCE_DIR} ${Python3_EXECUTABLE})
    set_tests_properties(ci_shards PROPERTIES TIMEOUT 120)
    add_test(NAME ci_flaky COMMAND sh ${CMAKE_SOURCE_DIR}/tests/ci_flaky.sh ${CMAKE_CTEST_COMMAND} ${CMAKE_BINARY_DIR} ${CMAKE_SOURCE_DIR})   # tests/ci/flaky.txt is well formed and names registered tests
    set_tests_properties(ci_flaky PROPERTIES TIMEOUT 60)
    add_test(NAME ci_skips_red COMMAND sh ${CMAKE_SOURCE_DIR}/tests/ci_skips_red.sh ${CMAKE_SOURCE_DIR})   # tools/ci_skips_red.sh: the Nightly's skipped tests are red unless tests/ci/nightly-skips.txt lists them
    set_tests_properties(ci_skips_red PROPERTIES TIMEOUT 60)
    add_test(NAME ci_workflows_parse COMMAND sh ${CMAKE_SOURCE_DIR}/tests/ci_workflows_parse.sh ${CMAKE_SOURCE_DIR} ${Python3_EXECUTABLE})   # every .github/workflows/*.yml is valid YAML
    set_tests_properties(ci_workflows_parse PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)
    add_test(NAME cd_data_fetch COMMAND sh ${CMAKE_SOURCE_DIR}/tests/cd_data_fetch.sh ${CMAKE_SOURCE_DIR})
    set_tests_properties(cd_data_fetch PROPERTIES TIMEOUT 60)
    add_test(NAME link_or_copy COMMAND sh ${CMAKE_SOURCE_DIR}/tests/link_or_copy.sh)   # tools/link_or_copy.sh: a symlink, or a copy under MSYS2
    set_tests_properties(link_or_copy PROPERTIES TIMEOUT 60)
    add_test(NAME car_card_windows COMMAND sh ${CMAKE_SOURCE_DIR}/tests/car_card_windows.sh ${CMAKE_SOURCE_DIR})   # car_card on a Windows shell tries only --generic, and says it skipped the rest
    set_tests_properties(car_card_windows PROPERTIES TIMEOUT 60)
    add_test(NAME pids_helper COMMAND sh ${CMAKE_SOURCE_DIR}/tests/pids_helper.sh)   # tools/pids.sh stops what a script started by id, never a same-named process of another
    set_tests_properties(pids_helper PROPERTIES TIMEOUT 60)
    add_test(NAME link_loopback_report COMMAND sh ${CMAKE_SOURCE_DIR}/tests/link_loopback_report.sh ${CMAKE_SOURCE_DIR})   # the failure report of tools/link_loopback.sh (set -e, pipefail) is not cut short by a log with nothing to match
    set_tests_properties(link_loopback_report PROPERTIES TIMEOUT 120 RESOURCE_LOCK link_loopback)
    add_test(NAME abs_drive_letter COMMAND sh ${CMAKE_SOURCE_DIR}/tests/abs_drive_letter.sh ${CMAKE_SOURCE_DIR})   # the scripts' abs() keeps a C:/ path: a Windows CD path was taken for a relative one and 27 tests skipped
    set_tests_properties(abs_drive_letter PROPERTIES TIMEOUT 60)
    add_test(NAME registered_with_interpreter COMMAND sh ${CMAKE_SOURCE_DIR}/tests/registered_with_interpreter.sh ${CMAKE_SOURCE_DIR})   # a test that runs a script has its interpreter in front: a bare script does not start on Windows
    set_tests_properties(registered_with_interpreter PROPERTIES TIMEOUT 60)
    add_test(NAME link_loopback_fresh COMMAND sh ${CMAKE_SOURCE_DIR}/tests/link_loopback_fresh.sh ${CMAKE_SOURCE_DIR})   # link_loopback.sh clears a machine's player folder of an earlier run into the same out folder (a rerun failed at results=segment with the old race type)
    set_tests_properties(link_loopback_fresh PROPERTIES TIMEOUT 120 RESOURCE_LOCK link_loopback)
    add_test(NAME link_loopback_video COMMAND sh ${CMAKE_SOURCE_DIR}/tests/link_loopback_video.sh ${CMAKE_SOURCE_DIR})   # link_loopback.sh: the hostclose host has a window on Windows (the windows video driver), everything else stays dummy
    set_tests_properties(link_loopback_video PROPERTIES TIMEOUT 120 RESOURCE_LOCK link_loopback)
    add_test(NAME link_loopback_joinafter COMMAND sh ${CMAKE_SOURCE_DIR}/tests/link_loopback_joinafter.sh ${CMAKE_SOURCE_DIR})   # link_loopback.sh joinafter: the late guest told the host closed after Control Central passes, as in lastguest; any other way back fails
    set_tests_properties(link_loopback_joinafter PROPERTIES TIMEOUT 300 RESOURCE_LOCK link_loopback)
    # the night's full Gate and the release that asks for it, one test a topic (tests/gate_nightly_<topic>.sh; the made-up gh's and the CI's names are tests/gate_nightly_lib.sh)
    set(TNFS_GATE_NIGHTLY_TESTS)
    set(TNFS_GATE_NIGHTLY_TOPICS names validate plan base release release_queue owner_docs workflows queue slow validate_wf issues same_day)
    foreach(topic ${TNFS_GATE_NIGHTLY_TOPICS})
        list(APPEND TNFS_GATE_NIGHTLY_TESTS gate_nightly_${topic})
        add_test(NAME gate_nightly_${topic} COMMAND sh ${CMAKE_SOURCE_DIR}/tests/gate_nightly_${topic}.sh ${CMAKE_SOURCE_DIR})
        set_tests_properties(gate_nightly_${topic} PROPERTIES TIMEOUT 150)   # the longest, release, 82 s on a loaded Mac with the others running (each script start is slow there)
    endforeach()
    add_test(NAME gate_base_runs COMMAND sh ${CMAKE_SOURCE_DIR}/tests/gate_base_runs.sh ${CMAKE_SOURCE_DIR})   # the pictures' reference: the newest green run of the Queue, the Nightly or gate.yml by hand (tools/gate_base.sh)
    set_tests_properties(gate_base_runs PROPERTIES TIMEOUT 120)
    add_test(NAME ctest_retry_once COMMAND sh ${CMAKE_SOURCE_DIR}/tests/ctest_retry_once.sh ${CMAKE_SOURCE_DIR})   # CI's one retry of a listed flaky test (tests/ci/retry-once.txt)
    set_tests_properties(ctest_retry_once PROPERTIES TIMEOUT 60)
    add_test(NAME tournament_auto_note COMMAND sh ${CMAKE_SOURCE_DIR}/tests/tournament_auto_note.sh ${CMAKE_SOURCE_DIR} ${CMAKE_COMMAND})   # what tournament_auto says in the public log when the game never ends
    set_tests_properties(tournament_auto_note PROPERTIES TIMEOUT 120)
    add_test(NAME gate_note_lines COMMAND sh ${CMAKE_SOURCE_DIR}/tests/gate_note_lines.sh ${CMAKE_SOURCE_DIR})   # what a failed game or editor run says in the public log (tests/gate_note.sh)
    set_tests_properties(gate_note_lines PROPERTIES TIMEOUT 60)
    add_test(NAME flaky_issue COMMAND sh ${CMAKE_SOURCE_DIR}/tests/flaky_issue.sh ${CMAKE_SOURCE_DIR})   # the issue «flaky: <test>» for a pass on the second try (tools/flaky_issue.sh)
    set_tests_properties(flaky_issue PROPERTIES TIMEOUT 60)
    add_test(NAME ctest_studio COMMAND sh ${CMAKE_SOURCE_DIR}/tests/ctest_studio.sh ${CMAKE_SOURCE_DIR})   # CI's test runs with the Studio's apart, warning only where asked (tools/ctest_studio.sh)
    set_tests_properties(ctest_studio PROPERTIES TIMEOUT 60)
    add_test(NAME studio_red_issue COMMAND sh ${CMAKE_SOURCE_DIR}/tests/studio_red_issue.sh ${CMAKE_SOURCE_DIR})   # the issue «Studio red» of a Candidate (tools/studio_red_issue.sh)
    set_tests_properties(studio_red_issue PROPERTIES TIMEOUT 60)
    add_test(NAME candidate_plan COMMAND sh ${CMAKE_SOURCE_DIR}/tests/candidate_plan.sh ${CMAKE_SOURCE_DIR})   # Candidate runs only when main moved and the Macs are free (tools/candidate_plan.sh)
    set_tests_properties(candidate_plan PROPERTIES TIMEOUT 60)
    add_test(NAME release_wait COMMAND sh ${CMAKE_SOURCE_DIR}/tests/release_wait.sh ${CMAKE_SOURCE_DIR})   # Candidate's Validate waits while a release runs (tools/release_wait.sh)
    set_tests_properties(release_wait PROPERTIES TIMEOUT 60)
    if(EXISTS "${CMAKE_SOURCE_DIR}/original/SIMDATA")   # the lists name the tests that need the CD data: a build without it has not registered them
        set(TNFS_LISTS_CD cd)
    else()
        set(TNFS_LISTS_CD nocd)
    endif()
    add_test(NAME labels_slow_signal COMMAND sh ${CMAKE_SOURCE_DIR}/tests/labels_slow_signal.sh ${CMAKE_CTEST_COMMAND} ${CMAKE_BINARY_DIR} ${CMAKE_SOURCE_DIR} ${TNFS_LISTS_CD})   # no test is both slow and signal (this build's labels); every name in tests/ci's lists is a test
    set_tests_properties(labels_slow_signal PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)
    set(has_editor 0)
    set(has_launcher 0)
    if(TNFS_EDITOR)
        set(has_editor 1)
    endif()
    if(TNFS_LAUNCHER)
        set(has_launcher 1)
    endif()
    add_test(NAME labels_studio COMMAND sh ${CMAKE_SOURCE_DIR}/tests/labels_studio.sh ${CMAKE_CTEST_COMMAND} ${CMAKE_BINARY_DIR} ${has_editor} ${has_launcher})   # the label `studio` marks Studio's tests and no Manager or parity one
    set_tests_properties(labels_studio PROPERTIES TIMEOUT 60)
    add_test(NAME fetch_pinned COMMAND sh ${CMAKE_SOURCE_DIR}/tests/fetch_pinned.sh ${CMAKE_SOURCE_DIR})   # the release's downloads, checked when they come from a cache
    set_tests_properties(fetch_pinned PROPERTIES TIMEOUT 120)
    add_test(NAME deb_smoke_offline COMMAND sh ${CMAKE_SOURCE_DIR}/tests/deb_smoke_offline.sh ${CMAKE_SOURCE_DIR})   # an unreachable package mirror does not hold a release
    set_tests_properties(deb_smoke_offline PROPERTIES TIMEOUT 60)
    add_test(NAME menu_compare_python COMMAND sh ${CMAKE_SOURCE_DIR}/tests/menu_compare_python.sh ${CMAKE_SOURCE_DIR})
    set_tests_properties(menu_compare_python PROPERTIES TIMEOUT 120)
    add_test(NAME gate_pictures COMMAND sh ${CMAKE_SOURCE_DIR}/tests/gate_pictures.sh ${CMAKE_SOURCE_DIR})
    set_tests_properties(gate_pictures PROPERTIES TIMEOUT 180)
    add_test(NAME light_ab COMMAND sh ${CMAKE_SOURCE_DIR}/tests/light_ab.sh ${CMAKE_SOURCE_DIR})   # the light engines' A/B capture tool, with a made-up game
    set_tests_properties(light_ab PROPERTIES TIMEOUT 300)
    add_test(NAME local_checks COMMAND sh ${CMAKE_SOURCE_DIR}/tests/local_checks.sh ${CMAKE_SOURCE_DIR})
    set_tests_properties(local_checks PROPERTIES TIMEOUT 180)
    add_test(NAME gate_candidate COMMAND sh ${CMAKE_SOURCE_DIR}/tests/gate_candidate.sh ${CMAKE_SOURCE_DIR})
    set_tests_properties(gate_candidate PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
    add_test(NAME last_green COMMAND sh ${CMAKE_SOURCE_DIR}/tests/last_green.sh ${CMAKE_SOURCE_DIR})   # the commit a release tags: main's newest that gate_release_green.sh calls green
    set_tests_properties(last_green PROPERTIES TIMEOUT 60)
    add_test(NAME test_pass_rate COMMAND sh ${CMAKE_SOURCE_DIR}/tests/test_pass_rate.sh ${CMAKE_SOURCE_DIR})   # each test's pass rate in CI's job logs, per machine and build
    set_tests_properties(test_pass_rate PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)
endif()
# tools/menu_walk.sh fails a walk whose WAIT timed out (a stand-in for the game, no game data; skipped without timeout)
if(UNIX)
    add_test(NAME menu_walk_marks COMMAND sh ${CMAKE_SOURCE_DIR}/tests/menu_walk_marks.sh ${CMAKE_SOURCE_DIR})
    set_tests_properties(menu_walk_marks PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)
endif()
include(fuzz/fuzz.cmake)

# a test that cannot run (no CD data, no Pillow, no zsh, not this system) exits 77 and ctest says "Skipped": never "Passed". The tests whose scripts can do that; tests/skip_codes.py
# fails on a script that skips with exit 0, and on a test of such a script missing here
set(TNFS_SKIP_TESTS light_rows_game
    gate_candidate local_checks editor_new_car editor_ui_io editor_ui_io_light editor_ui_io_paint editor_ui_io_start editor_export_track track_new_generic track_kit mods_overlay car_piece_race_quick car_piece_race_giveup car_piece_race_finish
    car_piece_race_replay car_piece_race_refusals car_piece_race_stock ghost_race car_card_menus_cards car_card_menus_names car_card_menus_modes_stock car_card_menus_modes_restored car_card_menus_steps car_card_menus_replays showcase_setup_tile traffic_colours_race
    stock_screens_golden_stock stock_screens_golden_restored stock_screens_golden_restored-16x9 tweak_race_facts_A tweak_race_facts_B tweak_race_facts_C tweak_race_facts_compare
    lunar_menus_race lunar_menus_pause lunar_menus_best_times edition_menus_menus edition_menus_modes edition_menus_race edition_menus_trackrace track_menus_central track_menus_race track_menus_conditions track_menus_card track_menus_page track_menus_best_times track_menus_reverse track_menus_mirror
    track_piece_run car_own_behaviour popup_headlights_game track_new track_piece_drive track_piece_drive_names race_field_settings replay_police pause_map_added editor_e2e_track_a editor_e2e_track_b editor_e2e_car_a editor_e2e_car_b editor_copy_originals editor_tweak_list
    editor_tweak_pack editor_tweak_flows_a editor_tweak_flows_b editor_first_start_flow editor_tweak_game_data editor_original_psd_newer editor_car_dash_psd editor_e2e_diablo editor_traffic_car_panel_axxess editor_traffic_car_panel_copmust editor_real_workspace
    editor_e2e_cockpit editor_e2e_kit manager_catalogue_drive editor_import_race car_new car_card model_build mod_install_game_cars mod_install_game_tweak mod_install_game_before mod_install_game_tri mod_install_game_stock
    car_import_game car_resize_game car_texture_game car_kit_cli car_kit_migrate car_export_kits migration_acceptance reference_mod car_mask_psd track_mask_psd track_starter_psds dash_mask_psd
    dash_psd_update dash_color_draft spirited_logo spirited_icon replay_conditions_cd replay_conditions_recorded replay_conditions_extras replay_conditions_extras_old replay_conditions_mode_old
    replay_conditions_mode_recorded replay_conditions_mode_grip replay_conditions_storm replay_window_resizes_stock_to_restomod replay_window_resizes_same_shape
    replay_bare_game replay_pointer_wide replay_pointer_stock pause_replay pause_menu_sounds time_of_day_tint two_tracks_reflectors trail_frame_skip wipers)
foreach(t IN LISTS TNFS_SKIP_TESTS)
    if(TEST ${t})
        set_tests_properties(${t} PROPERTIES SKIP_RETURN_CODE 77)
    endif()
endforeach()
find_package(Python3 COMPONENTS Interpreter)
if(NOT EMSCRIPTEN AND Python3_FOUND)
    add_test(NAME skip_codes COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_SOURCE_DIR}/tests/skip_codes.py ${CMAKE_CTEST_COMMAND} ${CMAKE_BINARY_DIR} ${CMAKE_SOURCE_DIR})
    set_tests_properties(skip_codes PROPERTIES TIMEOUT 120)
endif()

# port: every test, whenever it was registered above, gets a scratch pref dir, so a test that starts tnfs with no --user (or forgets one) writes in the build, never in the player's own
# folder; pref_guard fails when a test has none (tests/pref_guard.py)
if(NOT EMSCRIPTEN)
    find_package(Python3 COMPONENTS Interpreter)   # (a CMake script read the whole listing anew for each value: 7 to 9 s)
    if(Python3_Interpreter_FOUND)
        set(tnfs_guard_python ${Python3_EXECUTABLE})
    else()
        set(tnfs_guard_python python3)   # none: the test fails where it is run, it is not left out
    endif()
    add_test(NAME pref_guard COMMAND ${tnfs_guard_python} -I ${CMAKE_SOURCE_DIR}/tests/pref_guard.py ${CMAKE_CTEST_COMMAND} ${CMAKE_BINARY_DIR})
    set_tests_properties(pref_guard PROPERTIES TIMEOUT 180)
    get_property(tnfs_all_tests DIRECTORY PROPERTY TESTS)
    foreach(t IN LISTS tnfs_all_tests)
        # TNFS_LOG_RAW: the log file as written, folders and all (log_path.h): tests look for their own scratch folders' paths in it, and those are under the home folder
        # TNFS_NO_SEND: not even a release build under test asks our API or sends it an event (update_sdl3.c)
        set_property(TEST ${t} APPEND PROPERTY ENVIRONMENT "TNFS_PREF_DIR=${CMAKE_BINARY_DIR}/test_pref" "TNFS_LOG_RAW=1" "TNFS_NO_SEND=1")
    endforeach()
endif()

# the tests that read the exe's tables install them from original/NFS_WIN.EXE first (tests/exe_tables_install.h; a no-op when the tables are in the source)
foreach(name config_dat screen_layout records_route records_import config_name mirror_on_dash modern_road follow_behind_rows live_full_detail view_pick_id mirror_scene_rows race_sound_trace)
    if(TARGET test_${name})
        target_compile_definitions(test_${name} PRIVATE TNFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    endif()
endforeach()
# the tests that link the game alone keep the player's files in memory (their own platform_read_user_file): the folder's tree reads that
# store, for the edition in use the records read (race_records_merge.h)
foreach(name records_route records_import records_glue_load records_glue_import best_times best_times_pages results_marks central_banner
        central_opponent central_rival_card central_warrior_keep cheat_switches live_mode_switch tournament_variants unlock_level)
    if(TARGET test_${name})
        target_sources(test_${name} PRIVATE tests/platform_user_tree_stub.c)
    endif()
endforeach()
# the tests that run the real game take the tables from the exe at its start-up: a hang (a poisoned or missing table) ends them in two minutes
# (five in a sanitizer build, where a loaded machine runs them at half the speed: day_plain_present took 111 s of 120 under ASan)
set(TNFS_GAME_TEST_TIMEOUT 120)
if(CMAKE_C_FLAGS MATCHES "-fsanitize")
    set(TNFS_GAME_TEST_TIMEOUT 300)
endif()
foreach(name mods_overlay track_new track_piece_drive track_piece_drive_names pause_map_added car_new model_build reference_mod two_tracks_reflectors trail_frame_skip rain_lamps_masked old_files_startup dev_data_default
             rain_night_headlights hud_lights_view_change hud_lights_strip menu_music_kept audio_slider_pointer audio_slider_focus audio_slider_stall audio_slider_taps variant_choice_kept tournament_cup_race tournament_cup_laps tournament_cup_clear tournament_cup_lit tournament_restart tournament_again series_stop shadow_without_light day_plain_present_a day_plain_present_b day_plain_present_c gen_sky_race gen_sky_race_sun gen_sky_race_tracks light_edit_reload light_edit_places light_no_tunnel_lines wipers tournament_auto series_load_save)
    if(TEST ${name})
        set_tests_properties(${name} PROPERTIES TIMEOUT ${TNFS_GAME_TEST_TIMEOUT})
    endif()
endforeach()
# track_new runs the game 20 times on a built track: 143 s on a loaded Mac, over the two minutes meant for a hang
if(TEST track_new)
    set_tests_properties(track_new PROPERTIES TIMEOUT 300)
endif()
# tournament_auto runs the game five times, the first a whole tournament of three races: about 180 s here, and some 410 s on a loaded CI Mac
if(TEST tournament_auto)
    set_tests_properties(tournament_auto PROPERTIES TIMEOUT 700)
endif()

# ---- ctest labels: every test gets a layer and a product, so `ctest -L unit` (or -L editor, -L "e2e;game" with -L twice) picks a set.
#   layer:   unit = a test_*/fuzz_* binary, in process, or a static check (a script that starts no program);
#            e2e = walks menus, races or editor flows, 20 s or more in release (the list below; measured, not guessed);
#            integration = every other script: starts the game, the editor or a tool for one short check.
#   product: core / game / editor / both, from what the test links (a binary) or the program the command starts (a script).
# A new test needs no edit here: a binary is unit, a script integration; add a slow script's name to TNFS_E2E_TESTS.
set(TNFS_STATIC_CHECKS
    readme_wording docs_modding text_binarized_lint car_mask_class_table track_mask_no_marks car_mask_psd masks_status track_mask_psd dash_mask_psd dash_psd_update
    frame_pick free_udp_ports spirited_logo spirited_icon profile_tables profile_tables_sabotage editor_ui_words
    editor_loose_text editor_headless_gate_log track_groups skip_codes ci_shards ci_flaky cd_data_fetch gate_pictures light_ab menu_compare_python local_checks gate_candidate last_green test_pass_rate ${TNFS_GATE_NIGHTLY_TESTS} gate_base_runs ctest_studio studio_red_issue ctest_retry_once flaky_issue gate_note_lines tournament_auto_note labels_slow_signal labels_studio candidate_plan release_wait fetch_pinned deb_smoke_offline)
set(TNFS_E2E_TESTS
    car_lamps_by_mask_game    editor_headless_track_a
    editor_headless_track_b editor_headless_track_c editor_headless_track_d editor_headless_track_e
    editor_headless_car_a
    editor_headless_car_b editor_headless_car_c editor_headless_car_d editor_headless_car_e
    editor_car_panel_clicks
    editor_new_car
    editor_model_flow_a editor_model_flow_b editor_model_flow_c editor_model_flow_d
    editor_light_window_a editor_light_window_b editor_light_window_c editor_light_window_d editor_light_window_e editor_light_window_f
    editor_original_track_flow_a
    editor_original_track_flow_b editor_original_track_flow_c editor_original_track_flow_d editor_original_track_flow_e
    studio_cli_cd studio_cli_edit studio_cli_car
    car_piece_race_giveup
    car_piece_race_finish
    car_piece_race_replay
    car_piece_race_stock
    ghost_race
    car_card_menus_cards
    car_card_menus_names
    car_card_menus_modes_stock
    car_card_menus_modes_restored
    car_card_menus_steps
    car_card_menus_replays
    showcase_setup_tile_restomod showcase_setup_tile_stock showcase_setup_tile_restored
    showcase_video_esc
    esc_held_fade
    stock_screens_golden_stock stock_screens_golden_restored stock_screens_golden_restored-16x9
    tweak_race_facts_clean tweak_race_facts_A tweak_race_facts_B tweak_race_facts_C tweak_race_facts_compare
    edition_menus_menus
    edition_menus_race
    track_light_fingerprint_AL track_light_fingerprint_CL track_light_fingerprint_CY track_light_fingerprint_TR
    car_lit_all_game_AL1 car_lit_all_game_AL2 car_lit_all_game_CL1 car_lit_all_game_CL2
    car_lit_all_game_CY1 car_lit_all_game_CY2 car_lit_all_game_TR1 car_lit_all_game_TR2
    light_drive_results_game
    light_drive_setup_game
    intro_pointer_hidden
    vegas_lamps_game_night vegas_lamps_game_day
    edition_menus_trackrace
    track_menus_race
    track_menus_reverse
    track_menus_mirror
    lunar_menus_race
    track_piece_run
    editor_e2e_track_a editor_e2e_track_b
    editor_copy_originals_cars_a editor_copy_originals_cars_b editor_copy_originals_tracks_a editor_copy_originals_tracks_b
    editor_tweak_parity_cars_a editor_tweak_parity_cars_b editor_tweak_parity_cars_c editor_tweak_parity_cars_d editor_tweak_parity_tracks_a editor_tweak_parity_tracks_b
    editor_traffic_car_panel_axxess editor_traffic_car_panel_copmust
    editor_real_workspace_ansx
    editor_real_workspace_ldiabl
    editor_real_workspace_tracks
    net_port_taken
    net_tiles_walk
    host_internet_walk
    host_command_line_walk
    pad_only_walk
    net_menu_sound_walk
    mod_install_game_before
    mod_install_game_tri
    car_import_game
    stats_mods_isolation
    stats_funnel_data
    menu_music_kept
    window_close_asks
    sigterm_closes_clean
    audio_slider_pointer
    audio_slider_focus
    audio_slider_stall
    audio_slider_taps
    variant_choice_kept tournament_cup_race tournament_cup_laps tournament_cup_clear tournament_cup_lit tournament_restart tournament_again series_stop tournament_auto
    live_mode_switch_race fullscreen_race drive_keeps_settings
    mods_live_switch_race
    boot_skip_chain_key boot_skip_chain_click)
# The label `studio`: a test of what only Studio has, which the downloads never contain. A binary whose sources, or a library's it links, are under editor/ or
# studio/; a script that starts a Studio program and neither the game nor the Manager; and Studio's own static checks. TNFS_GAME_TOO_TESTS would be taken by that
# rule and are the game's or the Manager's: the Manager's gauge, and the checks that the game and Studio agree (tests/labels_studio.sh)
set(TNFS_STUDIO_CHECKS editor_ui_words editor_loose_text editor_headless_gate_log)
set(TNFS_GAME_TOO_TESTS manager_gauge track_light_parity race_look_table editor_game_find)
# The sources under editor/ that the downloads compile too: a test of one blocks (name it in TNFS_GAME_TOO_TESTS and in tests/labels_studio.sh)
set(TNFS_SHIPPED_EDITOR_SOURCES editor/capture.c editor/game_find.c)
foreach(shipped tnfs tnfs-launcher)
    if(TARGET ${shipped})
        set(todo ${shipped})
        set(seen "")
        while(todo)
            list(POP_FRONT todo t)
            if(t IN_LIST seen OR NOT TARGET "${t}")
                continue()
            endif()
            list(APPEND seen "${t}")
            get_target_property(srcs "${t}" SOURCES)
            foreach(s IN LISTS srcs)
                string(REPLACE "${CMAKE_SOURCE_DIR}/" "" s "${s}")
                if(s MATCHES "^(editor|studio)/" AND NOT s IN_LIST TNFS_SHIPPED_EDITOR_SOURCES)
                    message(FATAL_ERROR "${shipped} compiles ${s}: its tests must block a release; add them to TNFS_GAME_TOO_TESTS and the file to TNFS_SHIPPED_EDITOR_SOURCES")
                endif()
            endforeach()
            get_target_property(libs "${t}" LINK_LIBRARIES)
            if(libs)
                list(APPEND todo ${libs})
            endif()
        endwhile()
    endif()
endforeach()
function(tnfs_of_studio target out)
    set(todo "${target}")
    set(seen "")
    while(todo)
        list(POP_FRONT todo t)
        if(t IN_LIST seen OR NOT TARGET "${t}")
            continue()
        endif()
        list(APPEND seen "${t}")
        get_target_property(srcs "${t}" SOURCES)
        foreach(s IN LISTS srcs)
            if(s MATCHES "^(${CMAKE_SOURCE_DIR}/)?(editor|studio)/")
                set(${out} ON PARENT_SCOPE)
                return()
            endif()
        endforeach()
        get_target_property(libs "${t}" LINK_LIBRARIES)
        if(libs)
            list(APPEND todo ${libs})
        endif()
    endwhile()
    set(${out} OFF PARENT_SCOPE)
endfunction()
get_directory_property(tnfs_all_tests TESTS)
set(tnfs_unlabeled "")
foreach(t IN LISTS tnfs_all_tests)
    get_property(tnfs_cmd GLOBAL PROPERTY "TNFS_TESTCMD_${t}")
    list(GET tnfs_cmd 0 tnfs_head)
    set(tnfs_text "${tnfs_cmd}")
    set(tnfs_layer "")
    set(tnfs_product core)
    if(TARGET "${tnfs_head}")      # add_test(NAME x COMMAND some_target): a binary of ours
        set(tnfs_layer unit)
        get_target_property(tnfs_libs "${tnfs_head}" LINK_LIBRARIES)
        get_target_property(tnfs_srcs "${tnfs_head}" SOURCES)
        if(NOT tnfs_libs)
            set(tnfs_libs "")
        endif()
        set(tnfs_game OFF)
        set(tnfs_editor OFF)
        if("tnfs_game" IN_LIST tnfs_libs)
            set(tnfs_game ON)
        endif()
        foreach(l IN LISTS tnfs_libs)
            if(l MATCHES "^(imgui|tnfs_tools)")
                set(tnfs_editor ON)
            endif()
        endforeach()
        foreach(s IN LISTS tnfs_srcs)
            if(s MATCHES "^(editor|studio)/")
                set(tnfs_editor ON)
            endif()
        endforeach()
        if(tnfs_game AND tnfs_editor)
            set(tnfs_product both)
        elseif(tnfs_game)
            set(tnfs_product game)
        elseif(tnfs_editor)
            set(tnfs_product editor)
        endif()
    elseif(t IN_LIST TNFS_STATIC_CHECKS)
        set(tnfs_layer unit)
    elseif(t IN_LIST TNFS_E2E_TESTS)
        set(tnfs_layer e2e)
    elseif(tnfs_head MATCHES "(^|/)(sh|bash|env|cmake|python[0-9.]*)$" OR tnfs_head MATCHES "\\.sh$")
        set(tnfs_layer integration)
    endif()
    if(tnfs_layer STREQUAL "")
        list(APPEND tnfs_unlabeled ${t})
        continue()
    endif()
    if(NOT tnfs_layer STREQUAL "unit" OR t IN_LIST TNFS_STATIC_CHECKS)
        # a script: the program it starts (the build's own path or the target generator expression in its command)
        set(tnfs_game OFF)
        set(tnfs_editor OFF)
        if(tnfs_text MATCHES "tnfs-track-editor|tnfs-studio|tnfs-launcher")
            set(tnfs_editor ON)
        endif()
        if(tnfs_text MATCHES "[:/$<]tnfs[>;/]|[:;]tnfs[;>]|/tnfs$|tnfs;")
            set(tnfs_game ON)
        endif()
        if(tnfs_game AND tnfs_editor)
            set(tnfs_product both)
        elseif(tnfs_game)
            set(tnfs_product game)
        elseif(tnfs_editor)
            set(tnfs_product editor)
        endif()
    endif()
    set_property(TEST ${t} APPEND PROPERTY LABELS "${tnfs_layer}" "${tnfs_product}")
    set(tnfs_studio OFF)
    if(TARGET "${tnfs_head}")
        tnfs_of_studio("${tnfs_head}" tnfs_studio)
    elseif(t IN_LIST TNFS_STUDIO_CHECKS OR (tnfs_text MATCHES "tnfs-track-editor|tnfs-studio" AND NOT tnfs_text MATCHES "tnfs-launcher"))
        set(tnfs_studio ON)
    endif()
    if(tnfs_studio AND NOT tnfs_product MATCHES "^(game|both)$" AND NOT t IN_LIST TNFS_GAME_TOO_TESTS)
        set_property(TEST ${t} APPEND PROPERTY LABELS studio)
    endif()
endforeach()
if(tnfs_unlabeled)
    list(JOIN tnfs_unlabeled " " tnfs_unlabeled_text)
    message(STATUS "ctest labels: no layer for: ${tnfs_unlabeled_text}")
endif()
# The label `slow`: the tests that take 50 s or more in tests/ci/costs-release.txt (the Linux runners' times, one `seconds name` line a test), so a run can leave them out (`ctest -LE slow`)
# and another can ask for them alone (`ctest -L slow`). The release file only: under the sanitizers every test is slower and the label would take quick UI checks out of a run. The costs files are
# what the CI refreshes, so the label follows them (both are configure dependencies: a refreshed file re-runs CMake). Only tests that exist get it.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/ci/costs-release.txt" "${CMAKE_CURRENT_SOURCE_DIR}/tests/ci/costs-asan.txt")
set(tnfs_slow "")
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/tests/ci/costs-release.txt" tnfs_cost_lines REGEX "^[0-9]")
foreach(tnfs_line IN LISTS tnfs_cost_lines)
    if(tnfs_line MATCHES "^([0-9]+)(\\.[0-9]+)? +([A-Za-z0-9_.-]+)$")
        set(tnfs_cost_whole "${CMAKE_MATCH_1}")
        set(tnfs_cost_name "${CMAKE_MATCH_3}")
        if(tnfs_cost_whole GREATER_EQUAL 50)
            list(APPEND tnfs_slow "${tnfs_cost_name}")
        endif()
    endif()
endforeach()
list(REMOVE_DUPLICATES tnfs_slow)   # labelled after the set `signal` below: a signal test is never slow too
# the label `docs`: the tests that read a docs path (*.md, docs/, notes/: tools/docs_path.sh). A merge queue group that changes only docs runs nothing else (gate.yml's job `docs`), so a test that reads
# a docs file must be here; tests/gate_nightly_workflows.sh names the set. They are scripts that need no build.
set(TNFS_DOCS_TESTS check_release_notes readme_wording profile_tables profile_tables_sabotage docs_modding)
foreach(t IN LISTS TNFS_DOCS_TESTS)
    if(TEST ${t})
        set_property(TEST ${t} APPEND PROPERTY LABELS docs)
    endif()
endforeach()
# the label `signal`: the tests that start several games that talk to each other (tools/link_loopback.sh) or wait on the wall clock of a loaded runner. They tell us something, but a red one
# is not proof of a bug, so no blocking run has them (gate.yml and validate.yml run `ctest -LE signal`); the Nightly's job signal runs them alone (`ctest -L signal`) and a red one opens an issue.
# The names are in tests/ci/signal.txt (a configure dependency; tools/test_pass_rate.sh reads it without a build). A test with the lock link_loopback must be there or in
# TNFS_LOOPBACK_SCRIPT_TESTS (the script's own checks: fake logs and games, no game binary, deterministic): configure stops otherwise.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tests/ci/signal.txt")
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/tests/ci/signal.txt" TNFS_SIGNAL_TESTS REGEX "^[A-Za-z0-9_.-]+$")
set(TNFS_LOOPBACK_SCRIPT_TESTS link_loopback_report link_loopback_fresh link_loopback_video link_loopback_joinafter)
# TNFS_LOOPBACK_PORT_TESTS: one game that opens the net port (a walk through Multiplayer): it takes the lock so that it never runs next to a signal test, and stays in the blocking runs
set(TNFS_LOOPBACK_PORT_TESTS pad_only_walk)
foreach(t IN LISTS TNFS_SIGNAL_TESTS)
    if(TEST ${t})
        set_property(TEST ${t} APPEND PROPERTY LABELS signal)
    endif()
endforeach()
# the label `net_smoke`: a few short signal tests that a merge queue group touching the network runs anyway, in release, each tried twice at most (gate.yml's job net-smoke).
# Only tests that passed 98 % or more of their Linux runs (tools/test_pass_rate.sh, the last 20 runs) go here: a red one stops a group, so a flaky one does not belong.
# Its number is in gate.yml's job net-smoke (tests/gate_nightly_queue.sh checks both)
set(TNFS_NET_SMOKE_TESTS net_kick_lobby net_join_typed_key)
foreach(t IN LISTS TNFS_NET_SMOKE_TESTS)
    if(TEST ${t})
        set_property(TEST ${t} APPEND PROPERTY LABELS net_smoke)
    endif()
endforeach()
get_property(tnfs_lock_tests DIRECTORY PROPERTY TESTS)
foreach(t IN LISTS tnfs_lock_tests)
    get_test_property(${t} RESOURCE_LOCK tnfs_lock)
    if("link_loopback" IN_LIST tnfs_lock AND NOT t IN_LIST TNFS_SIGNAL_TESTS AND NOT t IN_LIST TNFS_LOOPBACK_SCRIPT_TESTS AND NOT t IN_LIST TNFS_LOOPBACK_PORT_TESTS)
        message(FATAL_ERROR "${t} takes the lock link_loopback but is not in TNFS_SIGNAL_TESTS (several games at once) nor TNFS_LOOPBACK_SCRIPT_TESTS nor TNFS_LOOPBACK_PORT_TESTS")
    endif()
endforeach()
# the label `slow` (above): never on a signal test. No blocking run has those anyway, so slow would only count them twice and make a cost refresh look as if it took them out of the queue
set(tnfs_slow_got "")
foreach(t IN LISTS tnfs_slow)
    if(TEST ${t} AND NOT t IN_LIST TNFS_SIGNAL_TESTS)
        set_property(TEST ${t} APPEND PROPERTY LABELS slow)
        list(APPEND tnfs_slow_got ${t})
    endif()
endforeach()
list(LENGTH tnfs_slow_got tnfs_slow_n)
message(STATUS "ctest labels: ${tnfs_slow_n} tests are slow (50 s or more in costs-release.txt, signal tests left out)")
# Studio opens a project on a step, which shows that step's panels only. The tests of the panels themselves keep the room's whole layout; editor_project_steps is the test of the opening
get_property(tnfs_all_tests DIRECTORY PROPERTY TESTS)
foreach(t IN LISTS tnfs_all_tests)
    if(t MATCHES "^editor_" AND NOT t STREQUAL "editor_project_steps")
        set_property(TEST ${t} APPEND PROPERTY ENVIRONMENT TNFS_STUDIO_OPEN_STEP=off)
    endif()
endforeach()
