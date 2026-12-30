#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# Portable unit tests on the build host, under AddressSanitizer and UndefinedBehaviorSanitizer.
set -euo pipefail
# The tests call the code under test inside assert(), so NDEBUG must never reach them (-UNDEBUG below).
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
mkdir -p "$root/out"
run_test() {
    local name=$1
    shift
    clang++-18 -std=c++23 -stdlib=libstdc++ -Wall -Wextra -Werror -O1 -g -UNDEBUG \
        -fsanitize=address,undefined -I "$root/src" "$root/tests/$name.cpp" "$@" -o "$root/out/$name"
    "$root/out/$name"
}
# capture.c itself, with the SDK and the console's libraries replaced by tests/fake_avcap.h.
capture_cc() {
    clang-18 -std=gnu17 -Wall -Wextra -Werror -O1 -g -UNDEBUG -fsanitize=address,undefined -I "$root/src" -I "$root/tests" \
        -I "$root/tests/stubs" "$@"
}
run_capture_test() {
    local name=$1
    shift
    capture_cc "$root/tests/$name.c" "$@" -o "$root/out/$name"
    "$root/out/$name"
}
run_capture_test capture_records_test "-DGOLDEN=\"$root/tests/capture_records.golden\""
run_capture_test capture_open_test
run_capture_test capture_slots_test
run_capture_test probe_record_test
run_capture_test legacy4_record_test
run_capture_test capture_firmware_test
run_capture_test pad_insert_test
run_capture_test ra_resolve_test
run_capture_test start_phase_test
run_capture_test diag_test
run_capture_test diag_test -DPROSPERO_DEBUG=1
run_test experimental_test
run_test video_test
run_test capture_session_test "$root/src/capture/capture_session.cpp"
run_test capture_loss_test
# SharedCapture and the PS5 backend (C++) over capture.c: the fakes are C, so tests/shared_capture_fake.c is built alone.
capture_cc -c "$root/tests/shared_capture_fake.c" -o "$root/out/shared_capture_fake.o"
run_test shared_capture_test "$root/out/shared_capture_fake.o" "$root/src/platform/ps5/shared_capture.cpp" \
    "$root/src/platform/ps5/capture_backend.cpp" "$root/src/capture/capture_session.cpp" -pthread
run_test gamepad_map_test
run_test button_remap_test
run_test pad_test_test -pthread
run_test pad_roles_test
run_test pad_touch_test
run_test orientation_test
run_test keyboard_map_test
run_test text_typist_test
run_test hevc_refs_test
run_test loss_recovery_test
run_test loss_recovery_sim_test
run_test keyboard_pad_test
run_test client_app_test
run_test title_profile_test
run_test profile_list_edit_test
run_test listener_watch_test
run_test power_state_test
run_test service_restart_test
run_test upnp_test
run_test upnp_client_test -I "$root/tests/upnp_stubs" -pthread
run_test device_modes_test
run_test device_profiles_test
run_test device_follow_size_test
run_test profile_rules_test
run_test menu_access_test
run_test stream_list_test
run_test link_trace_test
run_test seat_list_test
run_test session_end_test
run_test session_run_test -pthread
run_test pad_release_test
run_test pass_control_test
run_test take_over_test
run_test input_transport_test
run_test stream_history_test
run_test capture_mode_test
run_test output_notice_test
run_test channel_choice_test
run_test frame_pacing_test
run_test keyframe_policy_test
run_test send_retry_test
run_test channel_map_test
run_test audio_meter_test
run_test audio_diagnostics_test
run_test hdr10_metadata_test
run_test titles_test "$root/src/apps/titles.cpp"
run_test mdns_test "$root/src/net/mdns.cpp"
run_test ra_choose_test
run_test mask_test
run_test probe_scrub_test
run_test log_filter_test
run_test remote_log_test
run_test host_control_test
run_test http_guard_test
run_test file_bridge_test "$root/src/control/file_bridge.cpp"
run_test data_location_test
run_test haptic_envelope_test
run_test pad_settings_test
run_test haptic_pcm_test
run_test haptic_retry_test
run_test haptic_block_test
run_test quit_policy_test
run_test launch_refusal_test
run_test running_view_test
run_test encoder_qp_test
run_test web_auth_test
run_test web_lines_test
run_test uuid_lines_test
run_test state_file_test
run_test app_access_test
run_test web_plain_test
run_test web_logs_test
run_test stream_health_test
run_test descriptor_clock_test
run_test log_throttle_test
run_test exposure_test
run_test thread_load_test
# The report's scrub (diag.cpp) includes itself as "app/psapp/...", as in app/tests/run.sh.
mkdir -p "$root/out/include/app"
ln -sfn "$root/app/src/psapp" "$root/out/include/app/psapp"
run_test privacy_leak_test "$root/app/src/psapp/diag.cpp" -I "$root/out/include"
# The web page's settings groups come from the app's option list and layout.
run_test web_settings_test "$root/app/src/psapp/conf.cpp" "$root/app/src/psapp/settings_layout.cpp" -I "$root/out/include"
# A new or changed log statement that can hold an address or a name must be looked at (and have a sample in privacy_leak_test).
bash "$root/scripts/check_log_sites.sh"
