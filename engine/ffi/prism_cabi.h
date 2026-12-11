/*
 * Prism Browser v0.1.0-alpha.89 — C-ABI Foreign Function Interface Header
 * SPDX-License-Identifier: MIT OR Apache-2.0
 */

#ifndef PRISM_ENGINE_FFI_PRISM_CABI_H_
#define PRISM_ENGINE_FFI_PRISM_CABI_H_

#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32) || defined(__CYGWIN__)
  #if defined(PRISM_CABI_BUILDING)
    #define PRISM_CABI_EXPORT __declspec(dllexport)
  #else
    #define PRISM_CABI_EXPORT __declspec(dllimport)
  #endif
#elif defined(__GNUC__) || defined(__clang__)
  #define PRISM_CABI_EXPORT __attribute__((visibility("default")))
#else
  #define PRISM_CABI_EXPORT
#endif

#ifdef __cplusplus
extern "C" {
#endif

enum PrismCabiError {
  PRISM_OK = 0,
  PRISM_ERR_INVALID_ARG = -1,
  PRISM_ERR_BUFFER_TOO_SMALL = -2,
  PRISM_ERR_INTERNAL = -3
};

PRISM_CABI_EXPORT const char* prism_engine_version(void);
PRISM_CABI_EXPORT int32_t prism_engine_module_count(void);

PRISM_CABI_EXPORT int32_t prism_biometrics_generate_trajectory(
    uint64_t seed,
    double x0,
    double y0,
    double x1,
    double y1,
    double target_w,
    char* out_json_buf,
    size_t buf_len);

PRISM_CABI_EXPORT int32_t prism_autofill_check_scope(
    const char* profile_a,
    const char* origin_a,
    const char* profile_b,
    const char* origin_b);

PRISM_CABI_EXPORT int32_t prism_webauthn_test_isolation(
    const char* profile_id,
    const char* rp_id,
    const char* attacker_profile_id);

PRISM_CABI_EXPORT int32_t prism_hardware_bus_is_blocked(const char* surface_id);

PRISM_CABI_EXPORT int32_t prism_canvas_verify_determinism(
    uint64_t seed,
    int32_t width,
    int32_t height);

PRISM_CABI_EXPORT int32_t prism_tls_validate_ja4_profile(const char* os_family);

PRISM_CABI_EXPORT int32_t prism_audio_verify_determinism(
    uint64_t seed,
    int32_t sample_rate);

PRISM_CABI_EXPORT int32_t prism_fonts_verify_os_allowlist(
    const char* os_family,
    const char* font_name);

PRISM_CABI_EXPORT int32_t prism_rects_verify_determinism(
    uint64_t seed,
    double width,
    double height);

PRISM_CABI_EXPORT int32_t prism_webrtc_check_policy(const char* policy_name);

PRISM_CABI_EXPORT int32_t prism_timezone_validate_iana(const char* tz_name);

PRISM_CABI_EXPORT int32_t prism_screen_validate_geometry(
    int32_t width,
    int32_t height,
    double dpr);

PRISM_CABI_EXPORT int32_t prism_webgl_validate_pair(
    const char* os_family,
    const char* renderer);

PRISM_CABI_EXPORT int32_t prism_ua_validate_coherence(
    const char* os_family,
    const char* user_agent);

PRISM_CABI_EXPORT int32_t prism_storage_validate_quota_tier(
    int32_t device_memory_gb,
    uint64_t quota_bytes);

PRISM_CABI_EXPORT int32_t prism_timing_clamp_microseconds(
    double raw_ms,
    double* out_clamped_ms);

PRISM_CABI_EXPORT int32_t prism_webgpu_validate_shader_tier(
    const char* gpu_vendor,
    int32_t subgroup_size);

PRISM_CABI_EXPORT int32_t prism_intl_validate_locale_coherence(
    const char* locale_tag,
    const char* timezone_iana);

PRISM_CABI_EXPORT int32_t prism_screen_quantize_letterbox(
    int32_t raw_width,
    int32_t raw_height,
    int32_t* out_width,
    int32_t* out_height);

PRISM_CABI_EXPORT int32_t prism_webrtc_validate_sctp_profile(
    int32_t max_message_size,
    int32_t max_channels);

PRISM_CABI_EXPORT int32_t prism_tls_verify_ticket_partition(
    const char* profile_a,
    const char* top_site_a,
    const char* profile_b,
    const char* top_site_b);

PRISM_CABI_EXPORT int32_t prism_webtransport_clamp_mtu(
    int32_t raw_mtu,
    int32_t* out_clamped_mtu);

PRISM_CABI_EXPORT int32_t prism_storage_verify_broadcast_scope(
    const char* profile_a,
    const char* top_site_a,
    const char* profile_b,
    const char* top_site_b);

PRISM_CABI_EXPORT int32_t prism_canvas_validate_color_space(
    const char* os_family,
    const char* color_space);

PRISM_CABI_EXPORT int32_t prism_pointer_lock_coarsen_delta(
    double raw_dx,
    double raw_dy,
    double* out_dx,
    double* out_dy);

PRISM_CABI_EXPORT int32_t prism_tls_validate_alpn_order(
    const char* alpn_csv);

PRISM_CABI_EXPORT int32_t prism_wasm_clamp_max_memory_pages(
    int32_t requested_pages,
    int32_t device_memory_gb,
    int32_t* out_clamped_pages);

PRISM_CABI_EXPORT int32_t prism_fonts_verify_bundled_visibility(
    const char* os_family,
    const char* font_family);

PRISM_CABI_EXPORT int32_t prism_timing_coarsen_intersection_ms(
    double raw_ms,
    double* out_ms);

PRISM_CABI_EXPORT int32_t prism_http2_validate_settings_order(
    const char* settings_csv);

PRISM_CABI_EXPORT int32_t prism_screen_quantize_resize_box(
    double raw_px,
    double* out_px);

PRISM_CABI_EXPORT int32_t prism_tls_validate_key_share_groups(
    const char* groups_csv);

PRISM_CABI_EXPORT int32_t prism_timing_clamp_event_duration_ms(
    double raw_ms,
    double* out_ms);

PRISM_CABI_EXPORT int32_t prism_tls_validate_sigalgs_order(
    const char* sigalgs_csv);

PRISM_CABI_EXPORT int32_t prism_timing_coarsen_loaf_ms(
    double raw_ms,
    double* out_ms);

PRISM_CABI_EXPORT int32_t prism_quic_clamp_datagram_frame_size(
    int32_t raw_bytes,
    int32_t* out_clamped_bytes);

PRISM_CABI_EXPORT int32_t prism_svg_quantize_path_length_px(
    double raw_px,
    double* out_px);

PRISM_CABI_EXPORT int32_t prism_tls_clamp_record_size_limit(
    uint32_t raw_bytes,
    uint32_t* out_bytes);

PRISM_CABI_EXPORT int32_t prism_webrtc_coarsen_ice_rtt_ms(
    double raw_ms,
    double* out_ms);

PRISM_CABI_EXPORT int32_t prism_tls_validate_cert_compression_algs(
    const char* algs_csv);

PRISM_CABI_EXPORT int32_t prism_webaudio_clamp_fft_bin_db(
    float raw_db,
    float* out_db);

PRISM_CABI_EXPORT int32_t prism_quic_validate_transport_params_order(
    const char* params_csv);

PRISM_CABI_EXPORT int32_t prism_canvas_clamp_text_metrics_px(
    double raw_px,
    double* out_px);

PRISM_CABI_EXPORT int32_t prism_http3_validate_qpack_table_cap(
    uint32_t raw_cap,
    uint32_t* out_cap);

PRISM_CABI_EXPORT int32_t prism_webgl2_clamp_uniform_vectors(
    uint32_t raw_limit,
    uint32_t tier_max,
    uint32_t* out_limit);

PRISM_CABI_EXPORT int32_t prism_storage_quantize_quota_mb(
    uint32_t raw_mb,
    uint32_t* out_mb);

PRISM_CABI_EXPORT int32_t prism_webgpu_clamp_workgroup_storage_bytes(
    uint32_t raw_bytes,
    uint32_t tier_max_bytes,
    uint32_t* out_bytes);

PRISM_CABI_EXPORT int32_t prism_ua_clamp_hardware_concurrency(
    uint32_t raw_cores,
    uint32_t* out_cores);

PRISM_CABI_EXPORT int32_t prism_webgpu_clamp_storage_buffer_alignment(
    uint32_t raw_alignment,
    uint32_t tier_min_alignment,
    uint32_t* out_alignment);

PRISM_CABI_EXPORT int32_t prism_fonts_clamp_colr_palette_entries(
    uint32_t raw_entries,
    uint32_t* out_entries);

PRISM_CABI_EXPORT int32_t prism_webgl2_clamp_max_color_attachments(
    uint32_t raw_attachments,
    uint32_t* out_attachments);

PRISM_CABI_EXPORT int32_t prism_quic_clamp_ack_delay_exponent(
    uint32_t raw_exponent,
    uint32_t* out_exponent);

PRISM_CABI_EXPORT int32_t prism_webgpu_clamp_max_bind_groups_plus_vertex_buffers(
    uint32_t raw_limit,
    uint32_t tier_max,
    uint32_t* out_limit);

PRISM_CABI_EXPORT int32_t prism_webrtc_coarsen_ice_pair_jitter_ms(
    double raw_ms,
    double* out_ms);

PRISM_CABI_EXPORT int32_t prism_webgpu_clamp_sampler_max_anisotropy(
    uint32_t raw_anisotropy,
    uint32_t tier_max,
    uint32_t* out_anisotropy);

PRISM_CABI_EXPORT int32_t prism_tls_clamp_key_update_record_cadence(
    uint64_t raw_records,
    uint64_t* out_records);

PRISM_CABI_EXPORT int32_t prism_canvas_clamp_shadow_blur_radius_px(
    double raw_radius_px,
    double* out_radius_px);

PRISM_CABI_EXPORT int32_t prism_timing_coarsen_element_render_time_ms(
    double raw_ms,
    double* out_ms);

PRISM_CABI_EXPORT int32_t prism_webgpu_clamp_vertex_buffer_array_stride(
    uint32_t raw_stride,
    uint32_t tier_max,
    uint32_t* out_stride);

PRISM_CABI_EXPORT int32_t prism_quic_bucket_path_challenge_padding_bytes(
    uint32_t raw_bytes,
    uint32_t* out_bytes);

PRISM_CABI_EXPORT int32_t prism_webgl2_clamp_max_uniform_block_size_bytes(
    uint32_t raw_bytes,
    uint32_t tier_max,
    uint32_t* out_bytes);

PRISM_CABI_EXPORT int32_t prism_wasm_clamp_multi_memory_count(
    uint32_t raw_count,
    uint32_t* out_count);

#ifdef __cplusplus
}
#endif

#endif
