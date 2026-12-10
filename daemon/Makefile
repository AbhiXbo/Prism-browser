# Copyright (c) 2026 Prism Browser Contributors.
# SPDX-License-Identifier: MIT OR Apache-2.0
# Build native C++20 Control Plane Daemon `prismd` (Zero Python Runtime)

CXX ?= g++
CXXFLAGS := -std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -pthread -DPRISM_CABI_BUILDING=1
INCLUDES := -I../engine/ffi -I../engine/src_overlay -I../engine/src_overlay/prism
LDFLAGS := -pthread
ifeq ($(OS),Windows_NT)
# Fully static Windows runtime (GCC + winpthreads + OpenSSL) so prismd.exe runs standalone.
LDFLAGS += -static -static-libgcc -static-libstdc++ -lcrypto -lws2_32 -lcrypt32
else
LDFLAGS += -lcrypto
endif

DAEMON_SRCS := src/main.cc src/crypto_vault.cc src/profile_store.cc src/proxy_relay.cc src/process_launcher.cc src/device_capture.cc src/sync_bundle.cc src/audit_ledger.cc src/profile_snapshot.cc src/policy_engine.cc src/collision_audit.cc src/totp_rfc6238.cc src/profile_ops.cc src/cookie_parser.cc src/daemon_stats.cc src/profile_search.cc src/proxy_probe.cc src/proxy_bulk_parser.cc src/engine_manifest.cc src/profile_tags.cc src/health_diagnostics.cc src/anchor_catalog.cc src/rate_limiter.cc src/profile_bundle.cc src/anchor_lookup.cc src/capture_ops.cc src/audit_summary.cc src/snapshot_ops.cc src/relay_summary.cc src/profile_validator.cc src/fleet_summary.cc src/profile_diff.cc src/engine_summary.cc src/capture_summary.cc src/tag_query.cc src/audit_query.cc src/batch_status.cc src/export_manifest.cc src/anchor_compat.cc src/profile_naming.cc src/snapshot_retention.cc src/anchor_recommender.cc src/tag_catalog.cc src/backup_verifier.cc src/readiness_report.cc src/proxy_validator.cc src/anchor_stats.cc src/quota_guard.cc src/audit_export.cc src/profile_drift.cc src/proxy_rotation.cc src/storage_budget.cc src/launch_preflight.cc src/fleet_hygiene.cc src/snapshot_diff.cc src/anchor_matrix.cc src/audit_verify_report.cc src/profile_clone_plan.cc src/relay_health.cc src/profile_export_plan.cc src/fleet_timeline.cc src/profile_health_score.cc src/capture_matrix.cc src/tag_matrix.cc src/fleet_compliance.cc src/fleet_capacity.cc src/engine_matrix.cc src/snapshot_summary.cc src/vault_status.cc src/profile_activity.cc src/fleet_alerts.cc src/fleet_inventory.cc src/anchor_diversity.cc src/security_posture.cc src/memory_safety_audit.cc src/release_manifest.cc src/proxy_audit.cc src/profile_scorecard.cc src/anchor_os_summary.cc src/fleet_readiness_matrix.cc src/audit_timeline_stats.cc src/profile_sync_status.cc src/anchor_gpu_summary.cc src/proxy_protocol_summary.cc src/snapshot_age_report.cc src/fleet_engine_distribution.cc src/anchor_locale_summary.cc src/fleet_tag_summary.cc src/anchor_screen_summary.cc src/fleet_anchor_coverage.cc src/audit_actor_summary.cc src/fleet_proxy_health.cc src/anchor_cpu_summary.cc src/fleet_os_distribution.cc src/capture_os_breakdown.cc src/fleet_health_summary.cc src/vault_key_status.cc src/fleet_policy_audit.cc src/relay_latency_summary.cc src/fleet_snapshot_coverage.cc src/engine_patch_summary.cc src/fleet_audit_digest.cc src/anchor_platform_matrix.cc src/bundled_font_registry.cc src/portable_key_status.cc src/rfp_isolation_status.cc src/relay_pool_diagnostics.cc src/cookie_isolation_audit.cc src/vault_rotation_plan.cc src/dns_partition_audit.cc src/shader_coherence_status.cc src/storage_partition_audit.cc src/tls_partition_status.cc src/network_header_coherence.cc src/media_surface_isolation.cc src/canvas_webgpu_coherence.cc src/vault_zero_knowledge_audit.cc src/webrtc_leak_audit.cc src/locale_sensor_coherence.cc src/webcodecs_peripheral_guard.cc src/fpi_network_summary.cc src/timing_precision_audit.cc src/relay_circuit_isolation.cc src/chips_bounce_isolation.cc src/vault_kdf_integrity.cc src/font_subframe_coherence.cc src/network_ech_alps_status.cc src/audio_webauthn_guard.cc src/cookiestore_sync_isolation.cc src/webgpu_pipeline_isolation.cc src/letterbox_sctp_audit.cc src/qpack_ticket_partition.cc src/bfcache_ime_guard.cc src/svcb_grease_guard.cc src/broadcast_clipboard_guard.cc src/http2_alpn_coherence.cc src/pointer_viewport_guard.cc src/quic_grease_coherence.cc src/wasm_font_visibility_guard.cc src/quic_spinbit_settings_guard.cc src/dtls_relaxed_simd_audit.cc src/vault_key_rotation_audit.cc src/relay_dns_leak_guard.cc src/tls_keyshare_weblocks_guard.cc src/resize_observer_text_audit.cc src/privacy_sandbox_fpi_guard.cc src/loaf_quic_datagram_audit.cc src/css_media_font_synthesis_guard.cc src/webrtc_wasm_gc_audit.cc src/svg_tls_record_guard.cc src/webgpu_subgrid_fpi_audit.cc src/vault_passphrase_hygiene.cc src/relay_circuit_entropy_audit.cc src/canvas_text_metrics_guard.cc src/http3_qpack_entropy_audit.cc src/webaudio_fft_entropy_guard.cc src/quic_transport_order_audit.cc src/webgpu_workgroup_isolation_guard.cc src/fpi_tokens_locks_audit.cc src/webgpu_storage_alignment_guard.cc src/fonts_colr_palette_audit.cc src/scroll_timeline_privacy_guard.cc src/quic_udp_payload_audit.cc src/webgl2_canvas_blur_guard.cc src/quic_ack_fpi_audit.cc src/webgpu_ice_jitter_guard.cc src/quic_stream_fpi_audit.cc src/webgpu_sampler_anisotropy_guard.cc src/tls_key_update_fpi_audit.cc src/canvas_shadow_blur_guard.cc src/quic_idle_fpi_locks_audit.cc src/element_render_timing_guard.cc src/http3_priority_fpi_audit.cc src/webgl2_uniform_block_guard.cc src/wasm_multi_memory_fpi_audit.cc src/http_server.cc
ENGINE_SRCS := ../engine/ffi/prism_cabi.cc $(shell find ../engine/src_overlay/prism -name '*.cc' | sort)

all: prismd

prismd: $(DAEMON_SRCS) $(ENGINE_SRCS)
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(DAEMON_SRCS) $(ENGINE_SRCS) -o prismd $(LDFLAGS)

test: prismd
	./prismd --self-test

clean:
	rm -f prismd prismd.exe

.PHONY: all test clean
