# Copyright (c) 2026 Prism Browser Contributors.
# SPDX-License-Identifier: MIT OR Apache-2.0
# Build, run, and clean native C++20 unit tests for prismd

CXX ?= g++
CXXFLAGS := -std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -pthread
INCLUDES := -I../src -I../src/core -I../src/vault -I../src/profiles -I../src/snapshots -I../src/network -I../src/anchors -I../src/audit -I../src/privacy
LDFLAGS := -pthread -lcrypto

UNITS_BIN := test_prismd_units
SNAPSHOTS_TOTP_BIN := test_prismd_snapshots_and_totp
SEARCH_PROBE_BIN := test_prismd_search_and_probe
BULK_MANIFEST_BIN := test_prismd_bulk_and_manifest
META_DIAG_BIN := test_prismd_meta_and_diag
ANCHORS_RATELIMIT_BIN := test_prismd_anchors_and_ratelimit
BUNDLE_LOOKUP_BIN := test_prismd_bundle_and_lookup
CAPTURES_AUDIT_BIN := test_prismd_captures_and_audit
SNAPSHOTS_RELAYS_BIN := test_prismd_snapshots_and_relays
FLEET_VALIDATOR_BIN := test_prismd_fleet_and_validator
DIFF_ENGINES_BIN := test_prismd_diff_and_engines
CAPTURES_TAGS_BIN := test_prismd_captures_and_tags
AUDIT_BATCH_BIN := test_prismd_audit_and_batch
MANIFEST_COMPAT_BIN := test_prismd_manifest_and_compat
NAMING_RETENTION_BIN := test_prismd_naming_and_retention
RECOMMENDER_CATALOG_BIN := test_prismd_recommender_and_catalog
READINESS_VERIFY_BIN := test_prismd_readiness_and_verify
PROXY_ANCHOR_STATS_BIN := test_prismd_proxy_and_anchor_stats
QUOTA_AUDIT_EXPORT_BIN := test_prismd_quota_and_audit_export
DRIFT_ROTATION_BIN := test_prismd_drift_and_rotation
STORAGE_PREFLIGHT_BIN := test_prismd_storage_and_preflight
HYGIENE_SNAP_DIFF_BIN := test_prismd_hygiene_and_snapshot_diff
MATRIX_AUDIT_VERIFY_BIN := test_prismd_matrix_and_audit_verify
CLONE_RELAY_HEALTH_BIN := test_prismd_clone_plan_and_relay_health
EXPORT_TIMELINE_BIN := test_prismd_export_plan_and_timeline
HEALTH_CAP_MATRIX_BIN := test_prismd_health_score_and_capture_matrix
TAG_MATRIX_COMPLIANCE_BIN := test_prismd_tag_matrix_and_compliance
CAP_ENG_MATRIX_BIN := test_prismd_capacity_and_engine_matrix
SNAP_SUM_VAULT_BIN := test_prismd_snapshots_summary_and_vault_status
ACTIVITY_ALERTS_BIN := test_prismd_activity_and_alerts
INVENTORY_DIVERSITY_BIN := test_prismd_inventory_and_diversity
SEC_POSTURE_SAFETY_BIN := test_prismd_security_posture_and_safety
SYS_MAN_PROXY_AUDIT_BIN := test_prismd_system_manifest_and_proxy_audit
SCORECARD_OS_SUM_BIN := test_prismd_scorecard_and_os_summary
READINESS_AUDIT_STATS_BIN := test_prismd_readiness_matrix_and_audit_stats
SYNC_STATUS_GPU_SUM_BIN := test_prismd_sync_status_and_gpu_summary
PROXY_PROTO_SNAP_AGE_BIN := test_prismd_proxy_protocol_and_snapshot_age
ENG_DIST_LOCALE_SUM_BIN := test_prismd_engine_distribution_and_locale_summary
TAG_SCREEN_SUM_BIN := test_prismd_tag_summary_and_screen_summary
ANCHOR_COV_ACTORS_BIN := test_prismd_anchor_coverage_and_audit_actors
PROXY_HEALTH_CPU_SUM_BIN := test_prismd_proxy_health_and_cpu_summary
OS_DIST_CAP_BRK_BIN := test_prismd_os_distribution_and_capture_breakdown
HEALTH_SUM_VAULT_KEY_BIN := test_prismd_health_summary_and_vault_key_status
POLICY_AUDIT_RELAY_LAT_BIN := test_prismd_policy_audit_and_relay_latency
SNAP_COV_PATCH_SUM_BIN := test_prismd_snapshot_coverage_and_patch_summary
AUDIT_DIGEST_PLAT_MAT_BIN := test_prismd_audit_digest_and_platform_matrix
FONT_REG_PORTABLE_KEY_BIN := test_prismd_font_registry_and_portable_key
PARSERS_TOTP_EDGE_BIN := test_prismd_parsers_and_totp_edge_cases
RFP_RELAY_DIAG_BIN := test_prismd_rfp_and_relay_diagnostics
VAULT_SYNC_EDGE_BIN := test_prismd_vault_and_sync_bundle_edge_cases
COOKIE_ISO_VAULT_ROT_BIN := test_prismd_cookie_isolation_and_vault_rotation
RELAY_LAUNCHER_HARDEN_BIN := test_prismd_relay_and_launcher_hardening
RATE_LEDGER_HARDEN_BIN := test_prismd_rate_limiter_and_ledger_hardening
DNS_SHADER_COH_BIN := test_prismd_dns_partition_and_shader_coherence
STORE_SNAP_HARDEN_BIN := test_prismd_store_and_snapshot_hardening
POLICY_COLLISION_EDGE_BIN := test_prismd_policy_and_collision_edge_cases
STORAGE_TLS_PART_BIN := test_prismd_storage_and_tls_partition
SYNC_TAGS_HARDEN_BIN := test_prismd_sync_and_tags_hardening
QUOTA_BUDGET_EDGE_BIN := test_prismd_quota_and_storage_budget_edge_cases
NET_HDR_MEDIA_ISO_BIN := test_prismd_network_header_and_media_isolation
BUNDLE_PROXY_HARDEN_BIN := test_prismd_bundle_and_proxy_validator_hardening
CANVAS_ZK_VAULT_BIN := test_prismd_canvas_webgpu_and_zk_vault
BACKUP_COOKIE_HARDEN_BIN := test_prismd_backup_and_cookie_hardening
PROF_OPS_DIFF_EDGE_BIN := test_prismd_profile_ops_and_diff_edge_cases
AUDIT_Q_SUM_EDGE_BIN := test_prismd_audit_query_and_summary_edge_cases
WEBRTC_LOCALE_AUDIT_BIN := test_prismd_webrtc_and_locale_sensor_audit
PROBE_SEARCH_HARDEN_BIN := test_prismd_probe_and_search_hardening
ANCHOR_REC_COMPAT_EDGE_BIN := test_prismd_anchor_recommender_and_compat_edge_cases
WEBCODECS_FPI_NET_BIN := test_prismd_webcodecs_and_fpi_network
TOTP_VAULT_HARDEN_BIN := test_prismd_totp_and_vault_hardening
TIMING_CIRCUIT_ISO_BIN := test_prismd_timing_and_circuit_isolation
ROT_RELAY_HARDEN_BIN := test_prismd_rotation_and_relay_health_hardening
AUDIT_EXP_MAN_HARDEN_BIN := test_prismd_audit_export_and_manifest_hardening
VAL_QUOTA_HARDEN_BIN := test_prismd_validator_and_quota_hardening
CHIPS_KDF_BIN := test_prismd_chips_bounce_and_vault_kdf
PREFLIGHT_RET_HARDEN_BIN := test_prismd_preflight_budget_and_retention_hardening
FONT_ECH_ALPS_BIN := test_prismd_font_subframe_and_ech_alps
DRIFT_HYGIENE_HARDEN_BIN := test_prismd_drift_and_hygiene_hardening
SNAP_DIFF_VERIFY_HARDEN_BIN := test_prismd_snapshot_diff_and_verify_hardening
AUDIO_WEBAUTHN_COOKIESTORE_BIN := test_prismd_audio_webauthn_and_cookiestore_sync
CLONE_EXPORT_HARDEN_BIN := test_prismd_clone_and_export_plan_hardening
RELAY_TIMELINE_HARDEN_BIN := test_prismd_relay_health_and_timeline_hardening
WEBGPU_LETTERBOX_SCTP_BIN := test_prismd_webgpu_pipeline_and_letterbox_sctp
HEALTH_CAPTURE_HARDEN_BIN := test_prismd_health_score_and_capture_matrix_hardening
TAG_COMPLIANCE_HARDEN_BIN := test_prismd_tag_matrix_and_compliance_hardening
QPACK_BFCACHE_BIN := test_prismd_qpack_ticket_and_bfcache_ime
FLEET_CAP_ENG_HARDEN_BIN := test_prismd_fleet_capacity_and_engine_matrix_hardening
SNAP_VAULT_HARDEN_BIN := test_prismd_snapshot_summary_and_vault_status_hardening
ACT_ALERTS_HARDEN_BIN := test_prismd_activity_and_alerts_hardening
INV_DIV_HARDEN_BIN := test_prismd_inventory_and_diversity_hardening
SEC_MEM_HARDEN_BIN := test_prismd_security_posture_and_memory_hardening
SVCB_HTTP2_GUARDS_BIN := test_prismd_svcb_and_http2_guards
REL_MAN_PROXY_HARDEN_BIN := test_prismd_release_manifest_and_proxy_audit_hardening
SCORECARD_OS_HARDEN_BIN := test_prismd_scorecard_and_os_summary_hardening
READINESS_TL_HARDEN_BIN := test_prismd_readiness_matrix_and_timeline_hardening
SYNC_GPU_HARDEN_BIN := test_prismd_sync_status_and_gpu_summary_hardening
PROXY_SNAP_AGE_HARDEN_BIN := test_prismd_proxy_protocol_and_snapshot_age_hardening
QUIC_DTLS_GUARDS_BIN := test_prismd_quic_and_dtls_guards
ENG_LOC_HARDEN_BIN := test_prismd_engine_dist_and_locale_summary_hardening
TAG_SCR_HARDEN_BIN := test_prismd_tag_and_screen_summary_hardening
VAULT_ROT_DNS_BIN := test_prismd_vault_rotation_and_relay_dns
ANCHOR_COV_ACTORS_HARDEN_BIN := test_prismd_anchor_cov_and_actors_hardening
PROXY_CPU_HARDEN_BIN := test_prismd_proxy_health_and_cpu_summary_hardening
OS_CAP_HARDEN_BIN := test_prismd_os_dist_and_capture_breakdown_hardening
HEALTH_VAULT_HARDEN_BIN := test_prismd_health_summary_and_vault_key_hardening
POLICY_RELAY_HARDEN_BIN := test_prismd_policy_audit_and_relay_latency_hardening
TLS_WEBLOCKS_PRIV_BIN := test_prismd_tls_weblocks_privacy_guards
SNAP_COV_PATCH_HARDEN_BIN := test_prismd_snapshot_cov_and_patch_summary_hardening
AUDIT_DIGEST_PLAT_HARDEN_BIN := test_prismd_audit_digest_and_platform_matrix_hardening
FONT_REG_PORT_KEY_HARDEN_BIN := test_prismd_font_registry_and_portable_key_hardening
CSS_WEBRTC_PRIV_BIN := test_prismd_css_webrtc_privacy_guards
RELAY_LAUNCH_LEDGER_LIM_EDGE_BIN := test_prismd_relay_launcher_ledger_limiter_edge_cases
SVG_TLS_WEBGPU_SUBGRID_BIN := test_prismd_svg_tls_and_webgpu_subgrid_guards
VAULT_SYNC_CAP_EDGE_BIN := test_prismd_vault_sync_and_capture_edge_cases
TEST_BINS := $(UNITS_BIN) $(SNAPSHOTS_TOTP_BIN) $(SEARCH_PROBE_BIN) $(BULK_MANIFEST_BIN) $(META_DIAG_BIN) $(ANCHORS_RATELIMIT_BIN) $(BUNDLE_LOOKUP_BIN) $(CAPTURES_AUDIT_BIN) $(SNAPSHOTS_RELAYS_BIN) $(FLEET_VALIDATOR_BIN) $(DIFF_ENGINES_BIN) $(CAPTURES_TAGS_BIN) $(AUDIT_BATCH_BIN) $(MANIFEST_COMPAT_BIN) $(NAMING_RETENTION_BIN) $(RECOMMENDER_CATALOG_BIN) $(READINESS_VERIFY_BIN) $(PROXY_ANCHOR_STATS_BIN) $(QUOTA_AUDIT_EXPORT_BIN) $(DRIFT_ROTATION_BIN) $(STORAGE_PREFLIGHT_BIN) $(HYGIENE_SNAP_DIFF_BIN) $(MATRIX_AUDIT_VERIFY_BIN) $(CLONE_RELAY_HEALTH_BIN) $(EXPORT_TIMELINE_BIN) $(HEALTH_CAP_MATRIX_BIN) $(TAG_MATRIX_COMPLIANCE_BIN) $(CAP_ENG_MATRIX_BIN) $(SNAP_SUM_VAULT_BIN) $(ACTIVITY_ALERTS_BIN) $(INVENTORY_DIVERSITY_BIN) $(SEC_POSTURE_SAFETY_BIN) $(SYS_MAN_PROXY_AUDIT_BIN) $(SCORECARD_OS_SUM_BIN) $(READINESS_AUDIT_STATS_BIN) $(SYNC_STATUS_GPU_SUM_BIN) $(PROXY_PROTO_SNAP_AGE_BIN) $(ENG_DIST_LOCALE_SUM_BIN) $(TAG_SCREEN_SUM_BIN) $(ANCHOR_COV_ACTORS_BIN) $(PROXY_HEALTH_CPU_SUM_BIN) $(OS_DIST_CAP_BRK_BIN) $(HEALTH_SUM_VAULT_KEY_BIN) $(POLICY_AUDIT_RELAY_LAT_BIN) $(SNAP_COV_PATCH_SUM_BIN) $(AUDIT_DIGEST_PLAT_MAT_BIN) $(FONT_REG_PORTABLE_KEY_BIN) $(PARSERS_TOTP_EDGE_BIN) $(RFP_RELAY_DIAG_BIN) $(VAULT_SYNC_EDGE_BIN) $(COOKIE_ISO_VAULT_ROT_BIN) $(RELAY_LAUNCHER_HARDEN_BIN) $(RATE_LEDGER_HARDEN_BIN) $(DNS_SHADER_COH_BIN) $(STORE_SNAP_HARDEN_BIN) $(POLICY_COLLISION_EDGE_BIN) $(STORAGE_TLS_PART_BIN) $(SYNC_TAGS_HARDEN_BIN) $(QUOTA_BUDGET_EDGE_BIN) $(NET_HDR_MEDIA_ISO_BIN) $(BUNDLE_PROXY_HARDEN_BIN) $(CANVAS_ZK_VAULT_BIN) $(BACKUP_COOKIE_HARDEN_BIN) $(PROF_OPS_DIFF_EDGE_BIN) $(AUDIT_Q_SUM_EDGE_BIN) $(WEBRTC_LOCALE_AUDIT_BIN) $(PROBE_SEARCH_HARDEN_BIN) $(ANCHOR_REC_COMPAT_EDGE_BIN) $(WEBCODECS_FPI_NET_BIN) $(TOTP_VAULT_HARDEN_BIN) $(TIMING_CIRCUIT_ISO_BIN) $(ROT_RELAY_HARDEN_BIN) $(AUDIT_EXP_MAN_HARDEN_BIN) $(VAL_QUOTA_HARDEN_BIN) $(CHIPS_KDF_BIN) $(PREFLIGHT_RET_HARDEN_BIN) $(FONT_ECH_ALPS_BIN) $(DRIFT_HYGIENE_HARDEN_BIN) $(SNAP_DIFF_VERIFY_HARDEN_BIN) $(AUDIO_WEBAUTHN_COOKIESTORE_BIN) $(CLONE_EXPORT_HARDEN_BIN) $(RELAY_TIMELINE_HARDEN_BIN) $(WEBGPU_LETTERBOX_SCTP_BIN) $(HEALTH_CAPTURE_HARDEN_BIN) $(TAG_COMPLIANCE_HARDEN_BIN) $(QPACK_BFCACHE_BIN) $(FLEET_CAP_ENG_HARDEN_BIN) $(SNAP_VAULT_HARDEN_BIN) $(ACT_ALERTS_HARDEN_BIN) $(INV_DIV_HARDEN_BIN) $(SEC_MEM_HARDEN_BIN) $(SVCB_HTTP2_GUARDS_BIN) $(REL_MAN_PROXY_HARDEN_BIN) $(SCORECARD_OS_HARDEN_BIN) $(READINESS_TL_HARDEN_BIN) $(SYNC_GPU_HARDEN_BIN) $(PROXY_SNAP_AGE_HARDEN_BIN) $(QUIC_DTLS_GUARDS_BIN) $(ENG_LOC_HARDEN_BIN) $(TAG_SCR_HARDEN_BIN) $(VAULT_ROT_DNS_BIN) $(ANCHOR_COV_ACTORS_HARDEN_BIN) $(PROXY_CPU_HARDEN_BIN) $(OS_CAP_HARDEN_BIN) $(HEALTH_VAULT_HARDEN_BIN) $(POLICY_RELAY_HARDEN_BIN) $(TLS_WEBLOCKS_PRIV_BIN) $(SNAP_COV_PATCH_HARDEN_BIN) $(AUDIT_DIGEST_PLAT_HARDEN_BIN) $(FONT_REG_PORT_KEY_HARDEN_BIN) $(CSS_WEBRTC_PRIV_BIN) $(RELAY_LAUNCH_LEDGER_LIM_EDGE_BIN) $(SVG_TLS_WEBGPU_SUBGRID_BIN) $(VAULT_SYNC_CAP_EDGE_BIN) $(VAULT_HYGIENE_CIRCUIT_ENTROPY_BIN) $(PROBE_VAL_QUERY_QUOTA_EDGE_BIN) $(CANVAS_TEXT_HTTP3_QPACK_BIN) $(BULK_ROT_PREFLIGHT_VER_EDGE_BIN)

UNITS_SRCS := \
	test_prismd_units.cc \
	../src/audit/audit_ledger.cc \
	../src/profiles/collision_audit.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc

SNAPSHOTS_TOTP_SRCS := \
	test_prismd_snapshots_and_totp.cc \
	../src/profiles/profile_ops.cc \
	../src/profiles/profile_snapshot.cc \
	../src/profiles/profile_store.cc \
	../src/vault/crypto_vault.cc \
	../src/vault/totp_rfc6238.cc

SEARCH_PROBE_SRCS := \
	test_prismd_search_and_probe.cc \
	../src/profiles/profile_search.cc \
	../src/network/proxy_probe.cc

BULK_MANIFEST_SRCS := \
	test_prismd_bulk_and_manifest.cc \
	../src/anchors/engine_manifest.cc \
	../src/profiles/profile_store.cc \
	../src/vault/crypto_vault.cc \
	../src/network/proxy_bulk_parser.cc

META_DIAG_SRCS := \
	test_prismd_meta_and_diag.cc \
	../src/profiles/profile_tags.cc \
	../src/core/health_diagnostics.cc \
	../src/anchors/engine_manifest.cc \
	../src/audit/audit_ledger.cc \
	../src/profiles/profile_store.cc \
	../src/vault/crypto_vault.cc

ANCHORS_RATELIMIT_SRCS := \
	test_prismd_anchors_and_ratelimit.cc \
	../src/anchors/anchor_catalog.cc \
	../src/core/rate_limiter.cc

BUNDLE_LOOKUP_SRCS := \
	test_prismd_bundle_and_lookup.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_bundle.cc \
	../src/anchors/anchor_catalog.cc \
	../src/anchors/anchor_lookup.cc

CAPTURES_AUDIT_SRCS := \
	test_prismd_captures_and_audit.cc \
	../src/vault/crypto_vault.cc \
	../src/anchors/device_capture.cc \
	../src/anchors/capture_ops.cc \
	../src/audit/audit_ledger.cc \
	../src/audit/audit_summary.cc

SNAPSHOTS_RELAYS_SRCS := \
	test_prismd_snapshots_and_relays.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/snapshots/snapshot_ops.cc \
	../src/network/proxy_relay.cc \
	../src/network/relay_summary.cc

FLEET_VALIDATOR_SRCS := \
	test_prismd_fleet_and_validator.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/snapshots/snapshot_ops.cc \
	../src/network/proxy_relay.cc \
	../src/core/process_launcher.cc \
	../src/anchors/anchor_catalog.cc \
	../src/profiles/profile_validator.cc \
	../src/audit/fleet_summary.cc

DIFF_ENGINES_SRCS := \
	test_prismd_diff_and_engines.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_diff.cc \
	../src/anchors/engine_summary.cc

CAPTURES_TAGS_SRCS := \
	test_prismd_captures_and_tags.cc \
	../src/vault/crypto_vault.cc \
	../src/anchors/device_capture.cc \
	../src/anchors/capture_summary.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_tags.cc \
	../src/profiles/tag_query.cc

AUDIT_BATCH_SRCS := \
	test_prismd_audit_and_batch.cc \
	../src/vault/crypto_vault.cc \
	../src/audit/audit_ledger.cc \
	../src/audit/audit_query.cc \
	../src/profiles/profile_store.cc \
	../src/core/process_launcher.cc \
	../src/network/proxy_relay.cc \
	../src/profiles/profile_tags.cc \
	../src/profiles/batch_status.cc

MANIFEST_COMPAT_SRCS := \
	test_prismd_manifest_and_compat.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/snapshots/snapshot_ops.cc \
	../src/anchors/device_capture.cc \
	../src/core/export_manifest.cc \
	../src/anchors/anchor_catalog.cc \
	../src/anchors/anchor_lookup.cc \
	../src/anchors/anchor_compat.cc

NAMING_RETENTION_SRCS := \
	test_prismd_naming_and_retention.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_naming.cc \
	../src/profiles/profile_snapshot.cc \
	../src/snapshots/snapshot_retention.cc

RECOMMENDER_CATALOG_SRCS := \
	test_prismd_recommender_and_catalog.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_tags.cc \
	../src/anchors/anchor_catalog.cc \
	../src/anchors/anchor_recommender.cc \
	../src/profiles/tag_catalog.cc

READINESS_VERIFY_SRCS := \
	test_prismd_readiness_and_verify.cc \
	../src/vault/crypto_vault.cc \
	../src/core/backup_verifier.cc \
	../src/profiles/profile_store.cc \
	../src/anchors/engine_summary.cc \
	../src/audit/audit_ledger.cc \
	../src/anchors/device_capture.cc \
	../src/anchors/anchor_catalog.cc \
	../src/core/readiness_report.cc

PROXY_ANCHOR_STATS_SRCS := \
	test_prismd_proxy_and_anchor_stats.cc \
	../src/network/proxy_validator.cc \
	../src/anchors/anchor_catalog.cc \
	../src/anchors/anchor_stats.cc

QUOTA_AUDIT_EXPORT_SRCS := \
	test_prismd_quota_and_audit_export.cc \
	../src/vault/crypto_vault.cc \
	../src/audit/audit_ledger.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/snapshots/snapshot_ops.cc \
	../src/core/quota_guard.cc \
	../src/audit/audit_export.cc

DRIFT_ROTATION_SRCS := \
	test_prismd_drift_and_rotation.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/anchors/anchor_catalog.cc \
	../src/network/proxy_relay.cc \
	../src/network/proxy_validator.cc \
	../src/profiles/profile_drift.cc \
	../src/network/proxy_rotation.cc

STORAGE_PREFLIGHT_SRCS := \
	test_prismd_storage_and_preflight.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/snapshots/snapshot_ops.cc \
	../src/anchors/anchor_catalog.cc \
	../src/network/proxy_relay.cc \
	../src/core/storage_budget.cc \
	../src/core/launch_preflight.cc

HYGIENE_SNAP_DIFF_SRCS := \
	test_prismd_hygiene_and_snapshot_diff.cc \
	../src/audit/fleet_hygiene.cc \
	../src/snapshots/snapshot_diff.cc

MATRIX_AUDIT_VERIFY_SRCS := \
	test_prismd_matrix_and_audit_verify.cc \
	../src/vault/crypto_vault.cc \
	../src/audit/audit_ledger.cc \
	../src/anchors/anchor_catalog.cc \
	../src/anchors/anchor_matrix.cc \
	../src/audit/audit_verify_report.cc

CLONE_RELAY_HEALTH_SRCS := \
	test_prismd_clone_plan_and_relay_health.cc \
	../src/profiles/profile_clone_plan.cc \
	../src/network/relay_health.cc

EXPORT_TIMELINE_SRCS := \
	test_prismd_export_plan_and_timeline.cc \
	../src/vault/crypto_vault.cc \
	../src/audit/audit_ledger.cc \
	../src/profiles/profile_export_plan.cc \
	../src/audit/fleet_timeline.cc

HEALTH_CAP_MATRIX_SRCS := \
	test_prismd_health_score_and_capture_matrix.cc \
	../src/profiles/profile_health_score.cc \
	../src/anchors/capture_matrix.cc

TAG_MATRIX_COMPLIANCE_SRCS := \
	test_prismd_tag_matrix_and_compliance.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_tags.cc \
	../src/profiles/tag_matrix.cc \
	../src/audit/fleet_compliance.cc

CAP_ENG_MATRIX_SRCS := \
	test_prismd_capacity_and_engine_matrix.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/snapshots/snapshot_ops.cc \
	../src/network/proxy_relay.cc \
	../src/anchors/anchor_catalog.cc \
	../src/audit/fleet_capacity.cc \
	../src/anchors/engine_matrix.cc

SNAP_SUM_VAULT_SRCS := \
	test_prismd_snapshots_summary_and_vault_status.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/snapshots/snapshot_summary.cc \
	../src/vault/vault_status.cc

ACTIVITY_ALERTS_SRCS := \
	test_prismd_activity_and_alerts.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/network/proxy_relay.cc \
	../src/audit/audit_ledger.cc \
	../src/anchors/anchor_catalog.cc \
	../src/profiles/profile_activity.cc \
	../src/audit/fleet_alerts.cc

INVENTORY_DIVERSITY_SRCS := \
	test_prismd_inventory_and_diversity.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/network/proxy_relay.cc \
	../src/profiles/profile_tags.cc \
	../src/anchors/anchor_catalog.cc \
	../src/audit/fleet_inventory.cc \
	../src/anchors/anchor_diversity.cc

SEC_POSTURE_SAFETY_SRCS := \
	test_prismd_security_posture_and_safety.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/snapshots/snapshot_ops.cc \
	../src/network/proxy_relay.cc \
	../src/audit/audit_ledger.cc \
	../src/core/security_posture.cc \
	../src/core/memory_safety_audit.cc

SYS_MAN_PROXY_AUDIT_SRCS := \
	test_prismd_system_manifest_and_proxy_audit.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/snapshots/snapshot_ops.cc \
	../src/network/proxy_relay.cc \
	../src/audit/audit_ledger.cc \
	../src/anchors/anchor_catalog.cc \
	../src/core/release_manifest.cc \
	../src/network/proxy_audit.cc

SCORECARD_OS_SUM_SRCS := \
	test_prismd_scorecard_and_os_summary.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/network/proxy_relay.cc \
	../src/anchors/anchor_catalog.cc \
	../src/profiles/profile_health_score.cc \
	../src/profiles/profile_scorecard.cc \
	../src/anchors/anchor_os_summary.cc

READINESS_AUDIT_STATS_SRCS := \
	test_prismd_readiness_matrix_and_audit_stats.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/network/proxy_relay.cc \
	../src/anchors/anchor_catalog.cc \
	../src/audit/audit_ledger.cc \
	../src/core/launch_preflight.cc \
	../src/audit/fleet_readiness_matrix.cc \
	../src/audit/audit_timeline_stats.cc

SYNC_STATUS_GPU_SUM_SRCS := \
	test_prismd_sync_status_and_gpu_summary.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/audit/audit_ledger.cc \
	../src/anchors/anchor_catalog.cc \
	../src/profiles/profile_sync_status.cc \
	../src/anchors/anchor_gpu_summary.cc

PROXY_PROTO_SNAP_AGE_SRCS := \
	test_prismd_proxy_protocol_and_snapshot_age.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/network/proxy_relay.cc \
	../src/network/proxy_protocol_summary.cc \
	../src/snapshots/snapshot_age_report.cc

ENG_DIST_LOCALE_SUM_SRCS := \
	test_prismd_engine_distribution_and_locale_summary.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/anchors/anchor_catalog.cc \
	../src/audit/fleet_engine_distribution.cc \
	../src/anchors/anchor_locale_summary.cc

TAG_SCREEN_SUM_SRCS := \
	test_prismd_tag_summary_and_screen_summary.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_tags.cc \
	../src/anchors/anchor_catalog.cc \
	../src/audit/fleet_tag_summary.cc \
	../src/anchors/anchor_screen_summary.cc

ANCHOR_COV_ACTORS_SRCS := \
	test_prismd_anchor_coverage_and_audit_actors.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/audit/audit_ledger.cc \
	../src/anchors/anchor_catalog.cc \
	../src/audit/fleet_anchor_coverage.cc \
	../src/audit/audit_actor_summary.cc

PROXY_HEALTH_CPU_SUM_SRCS := \
	test_prismd_proxy_health_and_cpu_summary.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/network/proxy_relay.cc \
	../src/anchors/anchor_catalog.cc \
	../src/audit/fleet_proxy_health.cc \
	../src/anchors/anchor_cpu_summary.cc

OS_DIST_CAP_BRK_SRCS := \
	test_prismd_os_distribution_and_capture_breakdown.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/anchors/anchor_catalog.cc \
	../src/audit/fleet_os_distribution.cc \
	../src/anchors/capture_os_breakdown.cc

HEALTH_SUM_VAULT_KEY_SRCS := \
	test_prismd_health_summary_and_vault_key_status.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/network/proxy_relay.cc \
	../src/anchors/anchor_catalog.cc \
	../src/profiles/profile_health_score.cc \
	../src/audit/fleet_health_summary.cc \
	../src/vault/vault_key_status.cc

POLICY_AUDIT_RELAY_LAT_SRCS := \
	test_prismd_policy_audit_and_relay_latency.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/network/proxy_relay.cc \
	../src/anchors/anchor_catalog.cc \
	../src/audit/fleet_policy_audit.cc \
	../src/network/relay_latency_summary.cc

SNAP_COV_PATCH_SUM_SRCS := \
	test_prismd_snapshot_coverage_and_patch_summary.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/audit/fleet_snapshot_coverage.cc \
	../src/anchors/engine_patch_summary.cc

AUDIT_DIGEST_PLAT_MAT_SRCS := \
	test_prismd_audit_digest_and_platform_matrix.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/audit/audit_ledger.cc \
	../src/anchors/anchor_catalog.cc \
	../src/audit/fleet_audit_digest.cc \
	../src/anchors/anchor_platform_matrix.cc

FONT_REG_PORTABLE_KEY_SRCS := \
	test_prismd_font_registry_and_portable_key.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/anchors/bundled_font_registry.cc \
	../src/vault/portable_key_status.cc

PARSERS_TOTP_EDGE_SRCS := \
	test_prismd_parsers_and_totp_edge_cases.cc \
	../src/profiles/cookie_parser.cc \
	../src/vault/totp_rfc6238.cc \
	../src/network/proxy_bulk_parser.cc

RFP_RELAY_DIAG_SRCS := \
	test_prismd_rfp_and_relay_diagnostics.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/network/proxy_relay.cc \
	../src/privacy/rfp_isolation_status.cc \
	../src/network/relay_pool_diagnostics.cc

VAULT_SYNC_EDGE_SRCS := \
	test_prismd_vault_and_sync_bundle_edge_cases.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/vault/sync_bundle.cc

COOKIE_ISO_VAULT_ROT_SRCS := \
	test_prismd_cookie_isolation_and_vault_rotation.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/privacy/cookie_isolation_audit.cc \
	../src/vault/vault_rotation_plan.cc

RELAY_LAUNCHER_HARDEN_SRCS := \
	test_prismd_relay_and_launcher_hardening.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/network/proxy_relay.cc \
	../src/core/process_launcher.cc

RATE_LEDGER_HARDEN_SRCS := \
	test_prismd_rate_limiter_and_ledger_hardening.cc \
	../src/vault/crypto_vault.cc \
	../src/core/rate_limiter.cc \
	../src/audit/audit_ledger.cc

DNS_SHADER_COH_SRCS := \
	test_prismd_dns_partition_and_shader_coherence.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/network/proxy_relay.cc \
	../src/anchors/anchor_catalog.cc \
	../src/network/dns_partition_audit.cc \
	../src/privacy/shader_coherence_status.cc

STORE_SNAP_HARDEN_SRCS := \
	test_prismd_store_and_snapshot_hardening.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc

POLICY_COLLISION_EDGE_SRCS := \
	test_prismd_policy_and_collision_edge_cases.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/network/proxy_relay.cc \
	../src/profiles/policy_engine.cc \
	../src/profiles/collision_audit.cc

STORAGE_TLS_PART_SRCS := \
	test_prismd_storage_and_tls_partition.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/network/proxy_relay.cc \
	../src/privacy/storage_partition_audit.cc \
	../src/network/tls_partition_status.cc

SYNC_TAGS_HARDEN_SRCS := \
	test_prismd_sync_and_tags_hardening.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/vault/sync_bundle.cc \
	../src/profiles/profile_tags.cc

QUOTA_BUDGET_EDGE_SRCS := \
	test_prismd_quota_and_storage_budget_edge_cases.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/snapshots/snapshot_ops.cc \
	../src/core/quota_guard.cc \
	../src/core/storage_budget.cc

NET_HDR_MEDIA_ISO_SRCS := \
	test_prismd_network_header_and_media_isolation.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/network/network_header_coherence.cc \
	../src/privacy/media_surface_isolation.cc

BUNDLE_PROXY_HARDEN_SRCS := \
	test_prismd_bundle_and_proxy_validator_hardening.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_bundle.cc \
	../src/network/proxy_validator.cc

CANVAS_ZK_VAULT_SRCS := \
	test_prismd_canvas_webgpu_and_zk_vault.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/privacy/canvas_webgpu_coherence.cc \
	../src/vault/vault_zero_knowledge_audit.cc

BACKUP_COOKIE_HARDEN_SRCS := \
	test_prismd_backup_and_cookie_hardening.cc \
	../src/vault/crypto_vault.cc \
	../src/core/backup_verifier.cc \
	../src/profiles/cookie_parser.cc

PROF_OPS_DIFF_EDGE_SRCS := \
	test_prismd_profile_ops_and_diff_edge_cases.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_ops.cc \
	../src/profiles/profile_diff.cc

AUDIT_Q_SUM_EDGE_SRCS := \
	test_prismd_audit_query_and_summary_edge_cases.cc \
	../src/vault/crypto_vault.cc \
	../src/audit/audit_ledger.cc \
	../src/audit/audit_query.cc \
	../src/audit/audit_summary.cc

WEBRTC_LOCALE_AUDIT_SRCS := \
	test_prismd_webrtc_and_locale_sensor_audit.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/network/proxy_relay.cc \
	../src/privacy/webrtc_leak_audit.cc \
	../src/privacy/locale_sensor_coherence.cc

PROBE_SEARCH_HARDEN_SRCS := \
	test_prismd_probe_and_search_hardening.cc \
	../src/network/proxy_probe.cc \
	../src/profiles/profile_search.cc

ANCHOR_REC_COMPAT_EDGE_SRCS := \
	test_prismd_anchor_recommender_and_compat_edge_cases.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_tags.cc \
	../src/anchors/anchor_catalog.cc \
	../src/anchors/anchor_lookup.cc \
	../src/anchors/anchor_recommender.cc \
	../src/anchors/anchor_compat.cc

WEBCODECS_FPI_NET_SRCS := \
	test_prismd_webcodecs_and_fpi_network.cc \
	../src/privacy/webcodecs_peripheral_guard.cc \
	../src/network/fpi_network_summary.cc \
	../src/profiles/profile_store.cc \
	../src/network/proxy_relay.cc \
	../src/vault/crypto_vault.cc

TOTP_VAULT_HARDEN_SRCS := \
	test_prismd_totp_and_vault_hardening.cc \
	../src/vault/totp_rfc6238.cc \
	../src/vault/crypto_vault.cc

TIMING_CIRCUIT_ISO_SRCS := \
	test_prismd_timing_and_circuit_isolation.cc \
	../src/privacy/timing_precision_audit.cc \
	../src/network/relay_circuit_isolation.cc \
	../src/profiles/profile_store.cc \
	../src/vault/crypto_vault.cc

ROT_RELAY_HARDEN_SRCS := \
	test_prismd_rotation_and_relay_health_hardening.cc \
	../src/network/proxy_rotation.cc \
	../src/network/relay_health.cc \
	../src/profiles/profile_store.cc \
	../src/network/proxy_relay.cc \
	../src/network/proxy_validator.cc \
	../src/anchors/anchor_catalog.cc \
	../src/vault/crypto_vault.cc

AUDIT_EXP_MAN_HARDEN_SRCS := \
	test_prismd_audit_export_and_manifest_hardening.cc \
	../src/audit/audit_export.cc \
	../src/audit/audit_ledger.cc \
	../src/core/export_manifest.cc \
	../src/snapshots/snapshot_ops.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/anchors/device_capture.cc \
	../src/vault/crypto_vault.cc

VAL_QUOTA_HARDEN_SRCS := \
	test_prismd_validator_and_quota_hardening.cc \
	../src/profiles/profile_validator.cc \
	../src/core/quota_guard.cc \
	../src/snapshots/snapshot_ops.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/anchors/anchor_catalog.cc \
	../src/vault/crypto_vault.cc

CHIPS_KDF_SRCS := \
	test_prismd_chips_bounce_and_vault_kdf.cc \
	../src/network/chips_bounce_isolation.cc \
	../src/vault/vault_kdf_integrity.cc \
	../src/profiles/profile_store.cc \
	../src/vault/crypto_vault.cc

PREFLIGHT_RET_HARDEN_SRCS := \
	test_prismd_preflight_budget_and_retention_hardening.cc \
	../src/core/launch_preflight.cc \
	../src/core/storage_budget.cc \
	../src/snapshots/snapshot_retention.cc \
	../src/profiles/collision_audit.cc \
	../src/snapshots/snapshot_ops.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/network/proxy_relay.cc \
	../src/network/proxy_validator.cc \
	../src/anchors/anchor_catalog.cc \
	../src/vault/crypto_vault.cc

FONT_ECH_ALPS_SRCS := \
	test_prismd_font_subframe_and_ech_alps.cc \
	../src/privacy/font_subframe_coherence.cc \
	../src/network/network_ech_alps_status.cc \
	../src/profiles/profile_store.cc \
	../src/vault/crypto_vault.cc

DRIFT_HYGIENE_HARDEN_SRCS := \
	test_prismd_drift_and_hygiene_hardening.cc \
	../src/profiles/profile_drift.cc \
	../src/audit/fleet_hygiene.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/snapshots/snapshot_ops.cc \
	../src/anchors/anchor_catalog.cc \
	../src/network/proxy_relay.cc \
	../src/network/proxy_validator.cc \
	../src/vault/crypto_vault.cc

SNAP_DIFF_VERIFY_HARDEN_SRCS := \
	test_prismd_snapshot_diff_and_verify_hardening.cc \
	../src/snapshots/snapshot_diff.cc \
	../src/audit/audit_verify_report.cc \
	../src/audit/audit_ledger.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/vault/crypto_vault.cc

AUDIO_WEBAUTHN_COOKIESTORE_SRCS := \
	test_prismd_audio_webauthn_and_cookiestore_sync.cc \
	../src/privacy/audio_webauthn_guard.cc \
	../src/privacy/cookiestore_sync_isolation.cc \
	../src/profiles/profile_store.cc \
	../src/vault/crypto_vault.cc

CLONE_EXPORT_HARDEN_SRCS := \
	test_prismd_clone_and_export_plan_hardening.cc \
	../src/profiles/profile_clone_plan.cc \
	../src/profiles/profile_export_plan.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/vault/crypto_vault.cc

RELAY_TIMELINE_HARDEN_SRCS := \
	test_prismd_relay_health_and_timeline_hardening.cc \
	../src/network/relay_health.cc \
	../src/audit/fleet_timeline.cc \
	../src/network/proxy_relay.cc \
	../src/audit/audit_ledger.cc \
	../src/profiles/profile_store.cc \
	../src/vault/crypto_vault.cc

WEBGPU_LETTERBOX_SCTP_SRCS := \
	test_prismd_webgpu_pipeline_and_letterbox_sctp.cc \
	../src/privacy/webgpu_pipeline_isolation.cc \
	../src/privacy/letterbox_sctp_audit.cc \
	../src/profiles/profile_store.cc \
	../src/vault/crypto_vault.cc

HEALTH_CAPTURE_HARDEN_SRCS := \
	test_prismd_health_score_and_capture_matrix_hardening.cc \
	../src/profiles/profile_health_score.cc \
	../src/anchors/capture_matrix.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/vault/crypto_vault.cc

TAG_COMPLIANCE_HARDEN_SRCS := \
	test_prismd_tag_matrix_and_compliance_hardening.cc \
	../src/profiles/profile_tags.cc \
	../src/profiles/tag_matrix.cc \
	../src/audit/fleet_compliance.cc \
	../src/profiles/profile_store.cc \
	../src/vault/crypto_vault.cc

QPACK_BFCACHE_SRCS := \
	test_prismd_qpack_ticket_and_bfcache_ime.cc \
	../src/privacy/qpack_ticket_partition.cc \
	../src/privacy/bfcache_ime_guard.cc \
	../src/profiles/profile_store.cc \
	../src/vault/crypto_vault.cc

FLEET_CAP_ENG_HARDEN_SRCS := \
	test_prismd_fleet_capacity_and_engine_matrix_hardening.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/snapshots/snapshot_ops.cc \
	../src/network/proxy_relay.cc \
	../src/anchors/anchor_catalog.cc \
	../src/audit/fleet_capacity.cc \
	../src/anchors/engine_matrix.cc

SNAP_VAULT_HARDEN_SRCS := \
	test_prismd_snapshot_summary_and_vault_status_hardening.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/snapshots/snapshot_summary.cc \
	../src/vault/vault_status.cc

ACT_ALERTS_HARDEN_SRCS := \
	test_prismd_activity_and_alerts_hardening.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/network/proxy_relay.cc \
	../src/audit/audit_ledger.cc \
	../src/anchors/anchor_catalog.cc \
	../src/profiles/profile_activity.cc \
	../src/audit/fleet_alerts.cc

INV_DIV_HARDEN_SRCS := \
	test_prismd_inventory_and_diversity_hardening.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/network/proxy_relay.cc \
	../src/profiles/profile_tags.cc \
	../src/anchors/anchor_catalog.cc \
	../src/audit/fleet_inventory.cc \
	../src/anchors/anchor_diversity.cc

SEC_MEM_HARDEN_SRCS := \
	test_prismd_security_posture_and_memory_hardening.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/snapshots/snapshot_ops.cc \
	../src/network/proxy_relay.cc \
	../src/audit/audit_ledger.cc \
	../src/core/security_posture.cc \
	../src/core/memory_safety_audit.cc

SVCB_HTTP2_GUARDS_SRCS := \
	test_prismd_svcb_and_http2_guards.cc \
	../src/network/svcb_grease_guard.cc \
	../src/privacy/broadcast_clipboard_guard.cc \
	../src/network/http2_alpn_coherence.cc \
	../src/privacy/pointer_viewport_guard.cc \
	../src/profiles/profile_store.cc \
	../src/vault/crypto_vault.cc \
	../src/anchors/anchor_catalog.cc

REL_MAN_PROXY_HARDEN_SRCS := \
	test_prismd_release_manifest_and_proxy_audit_hardening.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/snapshots/snapshot_ops.cc \
	../src/network/proxy_relay.cc \
	../src/audit/audit_ledger.cc \
	../src/anchors/anchor_catalog.cc \
	../src/core/release_manifest.cc \
	../src/network/proxy_audit.cc

SCORECARD_OS_HARDEN_SRCS := \
	test_prismd_scorecard_and_os_summary_hardening.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/network/proxy_relay.cc \
	../src/anchors/anchor_catalog.cc \
	../src/profiles/profile_health_score.cc \
	../src/profiles/profile_scorecard.cc \
	../src/anchors/anchor_os_summary.cc

READINESS_TL_HARDEN_SRCS := \
	test_prismd_readiness_matrix_and_audit_stats.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/network/proxy_relay.cc \
	../src/anchors/anchor_catalog.cc \
	../src/audit/audit_ledger.cc \
	../src/core/launch_preflight.cc \
	../src/audit/fleet_readiness_matrix.cc \
	../src/audit/audit_timeline_stats.cc

SYNC_GPU_HARDEN_SRCS := \
	test_prismd_sync_status_and_gpu_summary_hardening.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/audit/audit_ledger.cc \
	../src/anchors/anchor_catalog.cc \
	../src/profiles/profile_sync_status.cc \
	../src/anchors/anchor_gpu_summary.cc

PROXY_SNAP_AGE_HARDEN_SRCS := \
	test_prismd_proxy_protocol_and_snapshot_age_hardening.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/network/proxy_relay.cc \
	../src/network/proxy_protocol_summary.cc \
	../src/snapshots/snapshot_age_report.cc

QUIC_DTLS_GUARDS_SRCS := \
	test_prismd_quic_and_dtls_guards.cc \
	../src/network/quic_grease_coherence.cc \
	../src/privacy/wasm_font_visibility_guard.cc \
	../src/network/quic_spinbit_settings_guard.cc \
	../src/network/dtls_relaxed_simd_audit.cc \
	../src/profiles/profile_store.cc \
	../src/vault/crypto_vault.cc \
	../src/anchors/anchor_catalog.cc

ENG_LOC_HARDEN_SRCS := \
	test_prismd_engine_distribution_and_locale_summary.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/anchors/anchor_catalog.cc \
	../src/audit/fleet_engine_distribution.cc \
	../src/anchors/anchor_locale_summary.cc

TAG_SCR_HARDEN_SRCS := \
	test_prismd_tag_summary_and_screen_summary.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_tags.cc \
	../src/anchors/anchor_catalog.cc \
	../src/audit/fleet_tag_summary.cc \
	../src/anchors/anchor_screen_summary.cc

VAULT_ROT_DNS_SRCS := \
	test_prismd_vault_rotation_and_relay_dns.cc \
	../src/vault/vault_key_rotation_audit.cc \
	../src/network/relay_dns_leak_guard.cc \
	../src/profiles/profile_store.cc \
	../src/vault/crypto_vault.cc \
	../src/anchors/anchor_catalog.cc

ANCHOR_COV_ACTORS_HARDEN_SRCS := \
	test_prismd_anchor_coverage_and_audit_actors.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/audit/audit_ledger.cc \
	../src/anchors/anchor_catalog.cc \
	../src/audit/fleet_anchor_coverage.cc \
	../src/audit/audit_actor_summary.cc

PROXY_CPU_HARDEN_SRCS := \
	test_prismd_proxy_health_and_cpu_summary_hardening.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/network/proxy_relay.cc \
	../src/anchors/anchor_catalog.cc \
	../src/audit/fleet_proxy_health.cc \
	../src/anchors/anchor_cpu_summary.cc

OS_CAP_HARDEN_SRCS := \
	test_prismd_os_dist_and_capture_breakdown_hardening.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/anchors/anchor_catalog.cc \
	../src/audit/fleet_os_distribution.cc \
	../src/anchors/capture_os_breakdown.cc

HEALTH_VAULT_HARDEN_SRCS := \
	test_prismd_health_summary_and_vault_key_hardening.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/network/proxy_relay.cc \
	../src/anchors/anchor_catalog.cc \
	../src/profiles/profile_health_score.cc \
	../src/audit/fleet_health_summary.cc \
	../src/vault/vault_key_status.cc

POLICY_RELAY_HARDEN_SRCS := \
	test_prismd_policy_audit_and_relay_latency_hardening.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/network/proxy_relay.cc \
	../src/anchors/anchor_catalog.cc \
	../src/audit/fleet_policy_audit.cc \
	../src/network/relay_latency_summary.cc

TLS_WEBLOCKS_PRIV_SRCS := \
	test_prismd_tls_weblocks_privacy_guards.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/network/tls_keyshare_weblocks_guard.cc \
	../src/privacy/resize_observer_text_audit.cc \
	../src/privacy/privacy_sandbox_fpi_guard.cc \
	../src/privacy/loaf_quic_datagram_audit.cc

SNAP_COV_PATCH_HARDEN_SRCS := \
	test_prismd_snapshot_cov_and_patch_summary_hardening.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/audit/fleet_snapshot_coverage.cc \
	../src/anchors/engine_patch_summary.cc

AUDIT_DIGEST_PLAT_HARDEN_SRCS := \
	test_prismd_audit_digest_and_platform_matrix_hardening.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/audit/audit_ledger.cc \
	../src/anchors/anchor_catalog.cc \
	../src/audit/fleet_audit_digest.cc \
	../src/anchors/anchor_platform_matrix.cc

FONT_REG_PORT_KEY_HARDEN_SRCS := \
	test_prismd_font_registry_and_portable_key_hardening.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/profiles/profile_snapshot.cc \
	../src/anchors/bundled_font_registry.cc \
	../src/vault/portable_key_status.cc

CSS_WEBRTC_PRIV_SRCS := \
	test_prismd_css_webrtc_privacy_guards.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/privacy/css_media_font_synthesis_guard.cc \
	../src/privacy/webrtc_wasm_gc_audit.cc

RELAY_LAUNCH_LEDGER_LIM_EDGE_SRCS := \
	test_prismd_relay_launcher_ledger_limiter_edge_cases.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/network/proxy_relay.cc \
	../src/core/process_launcher.cc \
	../src/audit/audit_ledger.cc \
	../src/core/rate_limiter.cc

SVG_TLS_WEBGPU_SUBGRID_SRCS := \
	test_prismd_svg_tls_and_webgpu_subgrid_guards.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/privacy/svg_tls_record_guard.cc \
	../src/privacy/webgpu_subgrid_fpi_audit.cc

VAULT_SYNC_CAP_EDGE_SRCS := \
	test_prismd_vault_sync_and_capture_edge_cases.cc \
	../src/vault/crypto_vault.cc \
	../src/profiles/profile_store.cc \
	../src/vault/sync_bundle.cc \
	../src/anchors/device_capture.cc

VAULT_HYGIENE_CIRCUIT_ENTROPY_BIN := test_prismd_vault_hygiene_and_circuit_entropy_guards
VAULT_HYGIENE_CIRCUIT_ENTROPY_SRCS := test_prismd_vault_hygiene_and_circuit_entropy_guards.cc ../src/vault/crypto_vault.cc ../src/profiles/profile_store.cc ../src/vault/vault_passphrase_hygiene.cc ../src/network/relay_circuit_entropy_audit.cc

PROBE_VAL_QUERY_QUOTA_EDGE_BIN := test_prismd_probe_validator_query_quota_edge_cases
PROBE_VAL_QUERY_QUOTA_EDGE_SRCS := test_prismd_probe_validator_query_quota_edge_cases.cc ../src/vault/crypto_vault.cc ../src/profiles/profile_store.cc ../src/profiles/profile_snapshot.cc ../src/audit/audit_ledger.cc ../src/network/proxy_probe.cc ../src/network/proxy_validator.cc ../src/audit/audit_query.cc ../src/core/quota_guard.cc

CANVAS_TEXT_HTTP3_QPACK_BIN := test_prismd_canvas_text_and_http3_qpack_guards
CANVAS_TEXT_HTTP3_QPACK_SRCS := test_prismd_canvas_text_and_http3_qpack_guards.cc ../src/vault/crypto_vault.cc ../src/profiles/profile_store.cc ../src/privacy/canvas_text_metrics_guard.cc ../src/network/http3_qpack_entropy_audit.cc

BULK_ROT_PREFLIGHT_VER_EDGE_BIN := test_prismd_bulk_rotation_preflight_verify_edge_cases
BULK_ROT_PREFLIGHT_VER_EDGE_SRCS := test_prismd_bulk_rotation_preflight_verify_edge_cases.cc ../src/vault/crypto_vault.cc ../src/profiles/profile_store.cc ../src/audit/audit_ledger.cc ../src/network/proxy_bulk_parser.cc ../src/network/proxy_validator.cc ../src/network/proxy_rotation.cc ../src/core/launch_preflight.cc ../src/audit/audit_verify_report.cc

WEBAUDIO_FFT_QUIC_ORDER_BIN := test_prismd_webaudio_fft_and_quic_transport_guards
WEBAUDIO_FFT_QUIC_ORDER_SRCS := test_prismd_webaudio_fft_and_quic_transport_guards.cc ../src/vault/crypto_vault.cc ../src/profiles/profile_store.cc ../src/privacy/webaudio_fft_entropy_guard.cc ../src/network/quic_transport_order_audit.cc

RELAY_SUMMARY_AUDIT_BUDGET_EDGE_BIN := test_prismd_relay_summary_audit_budget_edge_cases
RELAY_SUMMARY_AUDIT_BUDGET_EDGE_SRCS := test_prismd_relay_summary_audit_budget_edge_cases.cc ../src/vault/crypto_vault.cc ../src/profiles/profile_store.cc ../src/profiles/profile_snapshot.cc ../src/audit/audit_ledger.cc ../src/network/proxy_relay.cc ../src/network/relay_summary.cc ../src/network/relay_health.cc ../src/audit/audit_summary.cc ../src/snapshots/snapshot_ops.cc ../src/core/storage_budget.cc

TEST_BINS += $(WEBAUDIO_FFT_QUIC_ORDER_BIN) $(RELAY_SUMMARY_AUDIT_BUDGET_EDGE_BIN)

WEBGPU_WORKGROUP_FPI_TOKENS_BIN := test_prismd_webgpu_workgroup_and_fpi_tokens_guards
WEBGPU_WORKGROUP_FPI_TOKENS_SRCS := test_prismd_webgpu_workgroup_and_fpi_tokens_guards.cc ../src/vault/crypto_vault.cc ../src/profiles/profile_store.cc ../src/privacy/webgpu_workgroup_isolation_guard.cc ../src/network/fpi_tokens_locks_audit.cc

LATENCY_PROTO_TIMELINE_ACTOR_EDGE_BIN := test_prismd_latency_protocol_timeline_actor_edge_cases
LATENCY_PROTO_TIMELINE_ACTOR_EDGE_SRCS := test_prismd_latency_protocol_timeline_actor_edge_cases.cc ../src/vault/crypto_vault.cc ../src/profiles/profile_store.cc ../src/audit/audit_ledger.cc ../src/network/proxy_relay.cc ../src/network/relay_latency_summary.cc ../src/network/proxy_protocol_summary.cc ../src/audit/audit_timeline_stats.cc ../src/audit/audit_actor_summary.cc

TEST_BINS += $(WEBGPU_WORKGROUP_FPI_TOKENS_BIN) $(LATENCY_PROTO_TIMELINE_ACTOR_EDGE_BIN)

WEBGPU_ALIGN_COLR_PALETTE_BIN := test_prismd_webgpu_alignment_and_colr_palette_guards
WEBGPU_ALIGN_COLR_PALETTE_SRCS := test_prismd_webgpu_alignment_and_colr_palette_guards.cc ../src/vault/crypto_vault.cc ../src/profiles/profile_store.cc ../src/privacy/webgpu_storage_alignment_guard.cc ../src/privacy/fonts_colr_palette_audit.cc

PROXY_HEALTH_AUDIT_EXP_DIGEST_BIN := test_prismd_proxy_health_audit_export_digest_edge_cases
PROXY_HEALTH_AUDIT_EXP_DIGEST_SRCS := test_prismd_proxy_health_audit_export_digest_edge_cases.cc ../src/vault/crypto_vault.cc ../src/profiles/profile_store.cc ../src/audit/audit_ledger.cc ../src/network/proxy_relay.cc ../src/audit/fleet_proxy_health.cc ../src/network/proxy_audit.cc ../src/audit/audit_export.cc ../src/audit/fleet_audit_digest.cc

TEST_BINS += $(WEBGPU_ALIGN_COLR_PALETTE_BIN) $(PROXY_HEALTH_AUDIT_EXP_DIGEST_BIN)

SCROLL_TIMELINE_QUIC_UDP_BIN := test_prismd_scroll_timeline_and_quic_udp_guards
SCROLL_TIMELINE_QUIC_UDP_SRCS := test_prismd_scroll_timeline_and_quic_udp_guards.cc ../src/vault/crypto_vault.cc ../src/profiles/profile_store.cc ../src/privacy/scroll_timeline_privacy_guard.cc ../src/network/quic_udp_payload_audit.cc

CORE_RELAY_LAUNCHER_LEDGER_LIMITER_BIN := test_prismd_core_relay_launcher_ledger_limiter_hardening
CORE_RELAY_LAUNCHER_LEDGER_LIMITER_SRCS := test_prismd_core_relay_launcher_ledger_limiter_hardening.cc ../src/vault/crypto_vault.cc ../src/profiles/profile_store.cc ../src/network/proxy_relay.cc ../src/core/process_launcher.cc ../src/audit/audit_ledger.cc ../src/core/rate_limiter.cc

VAULT_FONT_CIRCUIT_HARDENING_BIN := test_prismd_vault_font_and_circuit_hardening
VAULT_FONT_CIRCUIT_HARDENING_SRCS := test_prismd_vault_font_and_circuit_hardening.cc ../src/vault/crypto_vault.cc ../src/profiles/profile_store.cc ../src/profiles/profile_snapshot.cc ../src/vault/vault_zero_knowledge_audit.cc ../src/anchors/bundled_font_registry.cc ../src/network/relay_circuit_isolation.cc

WEBGPU_ICE_QUIC_STREAM_BIN := test_prismd_webgpu_ice_and_quic_stream_guards
WEBGPU_ICE_QUIC_STREAM_SRCS := test_prismd_webgpu_ice_and_quic_stream_guards.cc ../src/vault/crypto_vault.cc ../src/profiles/profile_store.cc ../src/privacy/webgpu_ice_jitter_guard.cc ../src/network/quic_stream_fpi_audit.cc

RELAY_LAUNCHER_LEDGER_LIMITER_V2_BIN := test_prismd_relay_launcher_ledger_limiter_v2_hardening
RELAY_LAUNCHER_LEDGER_LIMITER_V2_SRCS := test_prismd_relay_launcher_ledger_limiter_v2_hardening.cc ../src/vault/crypto_vault.cc ../src/profiles/profile_store.cc ../src/network/proxy_relay.cc ../src/core/process_launcher.cc ../src/audit/audit_ledger.cc ../src/core/rate_limiter.cc
WEBGPU_SAMPLER_TLS_KEY_UPDATE_BIN := test_prismd_webgpu_sampler_and_tls_key_update_guards
WEBGPU_SAMPLER_TLS_KEY_UPDATE_SRCS := test_prismd_webgpu_sampler_and_tls_key_update_guards.cc ../src/vault/crypto_vault.cc ../src/profiles/profile_store.cc ../src/privacy/webgpu_sampler_anisotropy_guard.cc ../src/network/tls_key_update_fpi_audit.cc

VAULT_SYNC_RELAY_LAUNCHER_V2_BIN := test_prismd_vault_sync_relay_launcher_v2_hardening
VAULT_SYNC_RELAY_LAUNCHER_V2_SRCS := test_prismd_vault_sync_relay_launcher_v2_hardening.cc ../src/vault/crypto_vault.cc ../src/profiles/profile_store.cc ../src/vault/sync_bundle.cc ../src/anchors/bundled_font_registry.cc
CANVAS_SHADOW_QUIC_IDLE_BIN := test_prismd_canvas_shadow_blur_and_quic_idle_locks
CANVAS_SHADOW_QUIC_IDLE_SRCS := test_prismd_canvas_shadow_blur_and_quic_idle_locks.cc ../src/vault/crypto_vault.cc ../src/profiles/profile_store.cc ../src/privacy/canvas_shadow_blur_guard.cc ../src/network/quic_idle_fpi_locks_audit.cc

SNAPSHOT_POLICY_COLLISION_TOTP_V2_BIN := test_prismd_snapshot_policy_collision_totp_v2_hardening
SNAPSHOT_POLICY_COLLISION_TOTP_V2_SRCS := test_prismd_snapshot_policy_collision_totp_v2_hardening.cc ../src/vault/crypto_vault.cc ../src/profiles/profile_store.cc ../src/profiles/profile_snapshot.cc ../src/profiles/policy_engine.cc ../src/profiles/collision_audit.cc ../src/vault/totp_rfc6238.cc ../src/network/proxy_relay.cc
ELEMENT_RENDER_HTTP3_PRIORITY_BIN := test_prismd_element_render_timing_and_http3_priority
ELEMENT_RENDER_HTTP3_PRIORITY_SRCS := test_prismd_element_render_timing_and_http3_priority.cc ../src/vault/crypto_vault.cc ../src/profiles/profile_store.cc ../src/privacy/element_render_timing_guard.cc ../src/network/http3_priority_fpi_audit.cc
COOKIE_SEARCH_PROBE_TAGS_V2_BIN := test_prismd_cookie_search_probe_tags_v2_hardening
COOKIE_SEARCH_PROBE_TAGS_V2_SRCS := test_prismd_cookie_search_probe_tags_v2_hardening.cc ../src/vault/crypto_vault.cc ../src/profiles/profile_store.cc ../src/profiles/cookie_parser.cc ../src/profiles/profile_search.cc ../src/network/proxy_probe.cc ../src/profiles/profile_tags.cc
M3_CORE_ERROR_PATHS_BIN := test_m3_core_error_paths
M3_CORE_ERROR_PATHS_SRCS := test_m3_core_error_paths.cc ../src/vault/crypto_vault.cc ../src/audit/audit_ledger.cc ../src/core/rate_limiter.cc
TEST_BINS += $(SCROLL_TIMELINE_QUIC_UDP_BIN) $(CORE_RELAY_LAUNCHER_LEDGER_LIMITER_BIN) $(VAULT_FONT_CIRCUIT_HARDENING_BIN) $(WEBGPU_ICE_QUIC_STREAM_BIN) $(RELAY_LAUNCHER_LEDGER_LIMITER_V2_BIN) $(WEBGPU_SAMPLER_TLS_KEY_UPDATE_BIN) $(VAULT_SYNC_RELAY_LAUNCHER_V2_BIN) $(CANVAS_SHADOW_QUIC_IDLE_BIN) $(SNAPSHOT_POLICY_COLLISION_TOTP_V2_BIN) $(ELEMENT_RENDER_HTTP3_PRIORITY_BIN) $(COOKIE_SEARCH_PROBE_TAGS_V2_BIN) $(M3_CORE_ERROR_PATHS_BIN)

all: test

test:
	@set -e; \
	trap 'rm -f $(TEST_BINS)' EXIT; \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(UNITS_SRCS) -o $(UNITS_BIN) $(LDFLAGS); \
	./$(UNITS_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SNAPSHOTS_TOTP_SRCS) -o $(SNAPSHOTS_TOTP_BIN) $(LDFLAGS); \
	./$(SNAPSHOTS_TOTP_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SEARCH_PROBE_SRCS) -o $(SEARCH_PROBE_BIN) $(LDFLAGS); \
	./$(SEARCH_PROBE_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(BULK_MANIFEST_SRCS) -o $(BULK_MANIFEST_BIN) $(LDFLAGS); \
	./$(BULK_MANIFEST_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(META_DIAG_SRCS) -o $(META_DIAG_BIN) $(LDFLAGS); \
	./$(META_DIAG_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(ANCHORS_RATELIMIT_SRCS) -o $(ANCHORS_RATELIMIT_BIN) $(LDFLAGS); \
	./$(ANCHORS_RATELIMIT_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(BUNDLE_LOOKUP_SRCS) -o $(BUNDLE_LOOKUP_BIN) $(LDFLAGS); \
	./$(BUNDLE_LOOKUP_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) -I../../engine/ffi $(CAPTURES_AUDIT_SRCS) -o $(CAPTURES_AUDIT_BIN) -L../../engine/ffi -Wl,-rpath,'$$ORIGIN/../../engine/ffi' -lprism_engine $(LDFLAGS); \
	./$(CAPTURES_AUDIT_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SNAPSHOTS_RELAYS_SRCS) -o $(SNAPSHOTS_RELAYS_BIN) $(LDFLAGS); \
	./$(SNAPSHOTS_RELAYS_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(FLEET_VALIDATOR_SRCS) -o $(FLEET_VALIDATOR_BIN) $(LDFLAGS); \
	./$(FLEET_VALIDATOR_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(DIFF_ENGINES_SRCS) -o $(DIFF_ENGINES_BIN) $(LDFLAGS); \
	./$(DIFF_ENGINES_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) -I../../engine/ffi $(CAPTURES_TAGS_SRCS) -o $(CAPTURES_TAGS_BIN) -L../../engine/ffi -Wl,-rpath,'$$ORIGIN/../../engine/ffi' -lprism_engine $(LDFLAGS); \
	./$(CAPTURES_TAGS_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(AUDIT_BATCH_SRCS) -o $(AUDIT_BATCH_BIN) $(LDFLAGS); \
	./$(AUDIT_BATCH_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) -I../../engine/ffi $(MANIFEST_COMPAT_SRCS) -o $(MANIFEST_COMPAT_BIN) -L../../engine/ffi -Wl,-rpath,'$$ORIGIN/../../engine/ffi' -lprism_engine $(LDFLAGS); \
	./$(MANIFEST_COMPAT_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(NAMING_RETENTION_SRCS) -o $(NAMING_RETENTION_BIN) $(LDFLAGS); \
	./$(NAMING_RETENTION_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(RECOMMENDER_CATALOG_SRCS) -o $(RECOMMENDER_CATALOG_BIN) $(LDFLAGS); \
	./$(RECOMMENDER_CATALOG_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) -I../../engine/ffi $(READINESS_VERIFY_SRCS) -o $(READINESS_VERIFY_BIN) -L../../engine/ffi -Wl,-rpath,'$$ORIGIN/../../engine/ffi' -lprism_engine $(LDFLAGS); \
	./$(READINESS_VERIFY_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(PROXY_ANCHOR_STATS_SRCS) -o $(PROXY_ANCHOR_STATS_BIN) $(LDFLAGS); \
	./$(PROXY_ANCHOR_STATS_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(QUOTA_AUDIT_EXPORT_SRCS) -o $(QUOTA_AUDIT_EXPORT_BIN) $(LDFLAGS); \
	./$(QUOTA_AUDIT_EXPORT_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(DRIFT_ROTATION_SRCS) -o $(DRIFT_ROTATION_BIN) $(LDFLAGS); \
	./$(DRIFT_ROTATION_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(STORAGE_PREFLIGHT_SRCS) -o $(STORAGE_PREFLIGHT_BIN) $(LDFLAGS); \
	./$(STORAGE_PREFLIGHT_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(HYGIENE_SNAP_DIFF_SRCS) -o $(HYGIENE_SNAP_DIFF_BIN) $(LDFLAGS); \
	./$(HYGIENE_SNAP_DIFF_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(MATRIX_AUDIT_VERIFY_SRCS) -o $(MATRIX_AUDIT_VERIFY_BIN) $(LDFLAGS); \
	./$(MATRIX_AUDIT_VERIFY_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(CLONE_RELAY_HEALTH_SRCS) -o $(CLONE_RELAY_HEALTH_BIN) $(LDFLAGS); \
	./$(CLONE_RELAY_HEALTH_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(EXPORT_TIMELINE_SRCS) -o $(EXPORT_TIMELINE_BIN) $(LDFLAGS); \
	./$(EXPORT_TIMELINE_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(HEALTH_CAP_MATRIX_SRCS) -o $(HEALTH_CAP_MATRIX_BIN) $(LDFLAGS); \
	./$(HEALTH_CAP_MATRIX_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(TAG_MATRIX_COMPLIANCE_SRCS) -o $(TAG_MATRIX_COMPLIANCE_BIN) $(LDFLAGS); \
	./$(TAG_MATRIX_COMPLIANCE_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(CAP_ENG_MATRIX_SRCS) -o $(CAP_ENG_MATRIX_BIN) $(LDFLAGS); \
	./$(CAP_ENG_MATRIX_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SNAP_SUM_VAULT_SRCS) -o $(SNAP_SUM_VAULT_BIN) $(LDFLAGS); \
	./$(SNAP_SUM_VAULT_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(ACTIVITY_ALERTS_SRCS) -o $(ACTIVITY_ALERTS_BIN) $(LDFLAGS); \
	./$(ACTIVITY_ALERTS_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(INVENTORY_DIVERSITY_SRCS) -o $(INVENTORY_DIVERSITY_BIN) $(LDFLAGS); \
	./$(INVENTORY_DIVERSITY_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SEC_POSTURE_SAFETY_SRCS) -o $(SEC_POSTURE_SAFETY_BIN) $(LDFLAGS); \
	./$(SEC_POSTURE_SAFETY_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SYS_MAN_PROXY_AUDIT_SRCS) -o $(SYS_MAN_PROXY_AUDIT_BIN) $(LDFLAGS); \
	./$(SYS_MAN_PROXY_AUDIT_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SCORECARD_OS_SUM_SRCS) -o $(SCORECARD_OS_SUM_BIN) $(LDFLAGS); \
	./$(SCORECARD_OS_SUM_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(READINESS_AUDIT_STATS_SRCS) -o $(READINESS_AUDIT_STATS_BIN) $(LDFLAGS); \
	./$(READINESS_AUDIT_STATS_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SYNC_STATUS_GPU_SUM_SRCS) -o $(SYNC_STATUS_GPU_SUM_BIN) $(LDFLAGS); \
	./$(SYNC_STATUS_GPU_SUM_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(PROXY_PROTO_SNAP_AGE_SRCS) -o $(PROXY_PROTO_SNAP_AGE_BIN) $(LDFLAGS); \
	./$(PROXY_PROTO_SNAP_AGE_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(ENG_DIST_LOCALE_SUM_SRCS) -o $(ENG_DIST_LOCALE_SUM_BIN) $(LDFLAGS); \
	./$(ENG_DIST_LOCALE_SUM_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(TAG_SCREEN_SUM_SRCS) -o $(TAG_SCREEN_SUM_BIN) $(LDFLAGS); \
	./$(TAG_SCREEN_SUM_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(ANCHOR_COV_ACTORS_SRCS) -o $(ANCHOR_COV_ACTORS_BIN) $(LDFLAGS); \
	./$(ANCHOR_COV_ACTORS_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(PROXY_HEALTH_CPU_SUM_SRCS) -o $(PROXY_HEALTH_CPU_SUM_BIN) $(LDFLAGS); \
	./$(PROXY_HEALTH_CPU_SUM_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(OS_DIST_CAP_BRK_SRCS) -o $(OS_DIST_CAP_BRK_BIN) $(LDFLAGS); \
	./$(OS_DIST_CAP_BRK_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(HEALTH_SUM_VAULT_KEY_SRCS) -o $(HEALTH_SUM_VAULT_KEY_BIN) $(LDFLAGS); \
	./$(HEALTH_SUM_VAULT_KEY_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(POLICY_AUDIT_RELAY_LAT_SRCS) -o $(POLICY_AUDIT_RELAY_LAT_BIN) $(LDFLAGS); \
	./$(POLICY_AUDIT_RELAY_LAT_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SNAP_COV_PATCH_SUM_SRCS) -o $(SNAP_COV_PATCH_SUM_BIN) $(LDFLAGS); \
	./$(SNAP_COV_PATCH_SUM_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(AUDIT_DIGEST_PLAT_MAT_SRCS) -o $(AUDIT_DIGEST_PLAT_MAT_BIN) $(LDFLAGS); \
	./$(AUDIT_DIGEST_PLAT_MAT_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(FONT_REG_PORTABLE_KEY_SRCS) -o $(FONT_REG_PORTABLE_KEY_BIN) $(LDFLAGS); \
	./$(FONT_REG_PORTABLE_KEY_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(PARSERS_TOTP_EDGE_SRCS) -o $(PARSERS_TOTP_EDGE_BIN) $(LDFLAGS); \
	./$(PARSERS_TOTP_EDGE_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(RFP_RELAY_DIAG_SRCS) -o $(RFP_RELAY_DIAG_BIN) $(LDFLAGS); \
	./$(RFP_RELAY_DIAG_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(VAULT_SYNC_EDGE_SRCS) -o $(VAULT_SYNC_EDGE_BIN) $(LDFLAGS); \
	./$(VAULT_SYNC_EDGE_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(COOKIE_ISO_VAULT_ROT_SRCS) -o $(COOKIE_ISO_VAULT_ROT_BIN) $(LDFLAGS); \
	./$(COOKIE_ISO_VAULT_ROT_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(RELAY_LAUNCHER_HARDEN_SRCS) -o $(RELAY_LAUNCHER_HARDEN_BIN) $(LDFLAGS); \
	./$(RELAY_LAUNCHER_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(RATE_LEDGER_HARDEN_SRCS) -o $(RATE_LEDGER_HARDEN_BIN) $(LDFLAGS); \
	./$(RATE_LEDGER_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(DNS_SHADER_COH_SRCS) -o $(DNS_SHADER_COH_BIN) $(LDFLAGS); \
	./$(DNS_SHADER_COH_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(STORE_SNAP_HARDEN_SRCS) -o $(STORE_SNAP_HARDEN_BIN) $(LDFLAGS); \
	./$(STORE_SNAP_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(POLICY_COLLISION_EDGE_SRCS) -o $(POLICY_COLLISION_EDGE_BIN) $(LDFLAGS); \
	./$(POLICY_COLLISION_EDGE_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(STORAGE_TLS_PART_SRCS) -o $(STORAGE_TLS_PART_BIN) $(LDFLAGS); \
	./$(STORAGE_TLS_PART_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SYNC_TAGS_HARDEN_SRCS) -o $(SYNC_TAGS_HARDEN_BIN) $(LDFLAGS); \
	./$(SYNC_TAGS_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(QUOTA_BUDGET_EDGE_SRCS) -o $(QUOTA_BUDGET_EDGE_BIN) $(LDFLAGS); \
	./$(QUOTA_BUDGET_EDGE_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(NET_HDR_MEDIA_ISO_SRCS) -o $(NET_HDR_MEDIA_ISO_BIN) $(LDFLAGS); \
	./$(NET_HDR_MEDIA_ISO_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(BUNDLE_PROXY_HARDEN_SRCS) -o $(BUNDLE_PROXY_HARDEN_BIN) $(LDFLAGS); \
	./$(BUNDLE_PROXY_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(CANVAS_ZK_VAULT_SRCS) -o $(CANVAS_ZK_VAULT_BIN) $(LDFLAGS); \
	./$(CANVAS_ZK_VAULT_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(BACKUP_COOKIE_HARDEN_SRCS) -o $(BACKUP_COOKIE_HARDEN_BIN) $(LDFLAGS); \
	./$(BACKUP_COOKIE_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(PROF_OPS_DIFF_EDGE_SRCS) -o $(PROF_OPS_DIFF_EDGE_BIN) $(LDFLAGS); \
	./$(PROF_OPS_DIFF_EDGE_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(AUDIT_Q_SUM_EDGE_SRCS) -o $(AUDIT_Q_SUM_EDGE_BIN) $(LDFLAGS); \
	./$(AUDIT_Q_SUM_EDGE_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(WEBRTC_LOCALE_AUDIT_SRCS) -o $(WEBRTC_LOCALE_AUDIT_BIN) $(LDFLAGS); \
	./$(WEBRTC_LOCALE_AUDIT_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(PROBE_SEARCH_HARDEN_SRCS) -o $(PROBE_SEARCH_HARDEN_BIN) $(LDFLAGS); \
	./$(PROBE_SEARCH_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(ANCHOR_REC_COMPAT_EDGE_SRCS) -o $(ANCHOR_REC_COMPAT_EDGE_BIN) $(LDFLAGS); \
	./$(ANCHOR_REC_COMPAT_EDGE_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(WEBCODECS_FPI_NET_SRCS) -o $(WEBCODECS_FPI_NET_BIN) $(LDFLAGS); \
	./$(WEBCODECS_FPI_NET_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(TOTP_VAULT_HARDEN_SRCS) -o $(TOTP_VAULT_HARDEN_BIN) $(LDFLAGS); \
	./$(TOTP_VAULT_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(TIMING_CIRCUIT_ISO_SRCS) -o $(TIMING_CIRCUIT_ISO_BIN) $(LDFLAGS); \
	./$(TIMING_CIRCUIT_ISO_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(ROT_RELAY_HARDEN_SRCS) -o $(ROT_RELAY_HARDEN_BIN) $(LDFLAGS); \
	./$(ROT_RELAY_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) -I../../engine/ffi $(AUDIT_EXP_MAN_HARDEN_SRCS) -o $(AUDIT_EXP_MAN_HARDEN_BIN) -L../../engine/ffi -Wl,-rpath,'$$ORIGIN/../../engine/ffi' -lprism_engine $(LDFLAGS); \
	./$(AUDIT_EXP_MAN_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(VAL_QUOTA_HARDEN_SRCS) -o $(VAL_QUOTA_HARDEN_BIN) $(LDFLAGS); \
	./$(VAL_QUOTA_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(CHIPS_KDF_SRCS) -o $(CHIPS_KDF_BIN) $(LDFLAGS); \
	./$(CHIPS_KDF_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(PREFLIGHT_RET_HARDEN_SRCS) -o $(PREFLIGHT_RET_HARDEN_BIN) $(LDFLAGS); \
	./$(PREFLIGHT_RET_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(FONT_ECH_ALPS_SRCS) -o $(FONT_ECH_ALPS_BIN) $(LDFLAGS); \
	./$(FONT_ECH_ALPS_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(DRIFT_HYGIENE_HARDEN_SRCS) -o $(DRIFT_HYGIENE_HARDEN_BIN) $(LDFLAGS); \
	./$(DRIFT_HYGIENE_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SNAP_DIFF_VERIFY_HARDEN_SRCS) -o $(SNAP_DIFF_VERIFY_HARDEN_BIN) $(LDFLAGS); \
	./$(SNAP_DIFF_VERIFY_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(AUDIO_WEBAUTHN_COOKIESTORE_SRCS) -o $(AUDIO_WEBAUTHN_COOKIESTORE_BIN) $(LDFLAGS); \
	./$(AUDIO_WEBAUTHN_COOKIESTORE_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(CLONE_EXPORT_HARDEN_SRCS) -o $(CLONE_EXPORT_HARDEN_BIN) $(LDFLAGS); \
	./$(CLONE_EXPORT_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(RELAY_TIMELINE_HARDEN_SRCS) -o $(RELAY_TIMELINE_HARDEN_BIN) $(LDFLAGS); \
	./$(RELAY_TIMELINE_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(WEBGPU_LETTERBOX_SCTP_SRCS) -o $(WEBGPU_LETTERBOX_SCTP_BIN) $(LDFLAGS); \
	./$(WEBGPU_LETTERBOX_SCTP_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(HEALTH_CAPTURE_HARDEN_SRCS) -o $(HEALTH_CAPTURE_HARDEN_BIN) $(LDFLAGS); \
	./$(HEALTH_CAPTURE_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(TAG_COMPLIANCE_HARDEN_SRCS) -o $(TAG_COMPLIANCE_HARDEN_BIN) $(LDFLAGS); \
	./$(TAG_COMPLIANCE_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(QPACK_BFCACHE_SRCS) -o $(QPACK_BFCACHE_BIN) $(LDFLAGS); \
	./$(QPACK_BFCACHE_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(FLEET_CAP_ENG_HARDEN_SRCS) -o $(FLEET_CAP_ENG_HARDEN_BIN) $(LDFLAGS); \
	./$(FLEET_CAP_ENG_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SNAP_VAULT_HARDEN_SRCS) -o $(SNAP_VAULT_HARDEN_BIN) $(LDFLAGS); \
	./$(SNAP_VAULT_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(ACT_ALERTS_HARDEN_SRCS) -o $(ACT_ALERTS_HARDEN_BIN) $(LDFLAGS); \
	./$(ACT_ALERTS_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(INV_DIV_HARDEN_SRCS) -o $(INV_DIV_HARDEN_BIN) $(LDFLAGS); \
	./$(INV_DIV_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SEC_MEM_HARDEN_SRCS) -o $(SEC_MEM_HARDEN_BIN) $(LDFLAGS); \
	./$(SEC_MEM_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SVCB_HTTP2_GUARDS_SRCS) -o $(SVCB_HTTP2_GUARDS_BIN) $(LDFLAGS); \
	./$(SVCB_HTTP2_GUARDS_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(REL_MAN_PROXY_HARDEN_SRCS) -o $(REL_MAN_PROXY_HARDEN_BIN) $(LDFLAGS); \
	./$(REL_MAN_PROXY_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SCORECARD_OS_HARDEN_SRCS) -o $(SCORECARD_OS_HARDEN_BIN) $(LDFLAGS); \
	./$(SCORECARD_OS_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(READINESS_TL_HARDEN_SRCS) -o $(READINESS_TL_HARDEN_BIN) $(LDFLAGS); \
	./$(READINESS_TL_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SYNC_GPU_HARDEN_SRCS) -o $(SYNC_GPU_HARDEN_BIN) $(LDFLAGS); \
	./$(SYNC_GPU_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(PROXY_SNAP_AGE_HARDEN_SRCS) -o $(PROXY_SNAP_AGE_HARDEN_BIN) $(LDFLAGS); \
	./$(PROXY_SNAP_AGE_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(QUIC_DTLS_GUARDS_SRCS) -o $(QUIC_DTLS_GUARDS_BIN) $(LDFLAGS); \
	./$(QUIC_DTLS_GUARDS_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(ENG_LOC_HARDEN_SRCS) -o $(ENG_LOC_HARDEN_BIN) $(LDFLAGS); \
	./$(ENG_LOC_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(TAG_SCR_HARDEN_SRCS) -o $(TAG_SCR_HARDEN_BIN) $(LDFLAGS); \
	./$(TAG_SCR_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(VAULT_ROT_DNS_SRCS) -o $(VAULT_ROT_DNS_BIN) $(LDFLAGS); \
	./$(VAULT_ROT_DNS_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(ANCHOR_COV_ACTORS_HARDEN_SRCS) -o $(ANCHOR_COV_ACTORS_HARDEN_BIN) $(LDFLAGS); \
	./$(ANCHOR_COV_ACTORS_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(PROXY_CPU_HARDEN_SRCS) -o $(PROXY_CPU_HARDEN_BIN) $(LDFLAGS); \
	./$(PROXY_CPU_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(OS_CAP_HARDEN_SRCS) -o $(OS_CAP_HARDEN_BIN) $(LDFLAGS); \
	./$(OS_CAP_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(HEALTH_VAULT_HARDEN_SRCS) -o $(HEALTH_VAULT_HARDEN_BIN) $(LDFLAGS); \
	./$(HEALTH_VAULT_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(POLICY_RELAY_HARDEN_SRCS) -o $(POLICY_RELAY_HARDEN_BIN) $(LDFLAGS); \
	./$(POLICY_RELAY_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(TLS_WEBLOCKS_PRIV_SRCS) -o $(TLS_WEBLOCKS_PRIV_BIN) $(LDFLAGS); \
	./$(TLS_WEBLOCKS_PRIV_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SNAP_COV_PATCH_HARDEN_SRCS) -o $(SNAP_COV_PATCH_HARDEN_BIN) $(LDFLAGS); \
	./$(SNAP_COV_PATCH_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(AUDIT_DIGEST_PLAT_HARDEN_SRCS) -o $(AUDIT_DIGEST_PLAT_HARDEN_BIN) $(LDFLAGS); \
	./$(AUDIT_DIGEST_PLAT_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(FONT_REG_PORT_KEY_HARDEN_SRCS) -o $(FONT_REG_PORT_KEY_HARDEN_BIN) $(LDFLAGS); \
	./$(FONT_REG_PORT_KEY_HARDEN_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(CSS_WEBRTC_PRIV_SRCS) -o $(CSS_WEBRTC_PRIV_BIN) $(LDFLAGS); \
	./$(CSS_WEBRTC_PRIV_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(RELAY_LAUNCH_LEDGER_LIM_EDGE_SRCS) -o $(RELAY_LAUNCH_LEDGER_LIM_EDGE_BIN) $(LDFLAGS); \
	./$(RELAY_LAUNCH_LEDGER_LIM_EDGE_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SVG_TLS_WEBGPU_SUBGRID_SRCS) -o $(SVG_TLS_WEBGPU_SUBGRID_BIN) $(LDFLAGS); \
	./$(SVG_TLS_WEBGPU_SUBGRID_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) -I../../engine/ffi $(VAULT_SYNC_CAP_EDGE_SRCS) -o $(VAULT_SYNC_CAP_EDGE_BIN) -L../../engine/ffi -Wl,-rpath,'$$ORIGIN/../../engine/ffi' -lprism_engine $(LDFLAGS); \
	./$(VAULT_SYNC_CAP_EDGE_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(VAULT_HYGIENE_CIRCUIT_ENTROPY_SRCS) -o $(VAULT_HYGIENE_CIRCUIT_ENTROPY_BIN) $(LDFLAGS); \
	./$(VAULT_HYGIENE_CIRCUIT_ENTROPY_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(PROBE_VAL_QUERY_QUOTA_EDGE_SRCS) -o $(PROBE_VAL_QUERY_QUOTA_EDGE_BIN) $(LDFLAGS); \
	./$(PROBE_VAL_QUERY_QUOTA_EDGE_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(CANVAS_TEXT_HTTP3_QPACK_SRCS) -o $(CANVAS_TEXT_HTTP3_QPACK_BIN) $(LDFLAGS); \
	./$(CANVAS_TEXT_HTTP3_QPACK_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(BULK_ROT_PREFLIGHT_VER_EDGE_SRCS) -o $(BULK_ROT_PREFLIGHT_VER_EDGE_BIN) $(LDFLAGS); \
	./$(BULK_ROT_PREFLIGHT_VER_EDGE_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(WEBAUDIO_FFT_QUIC_ORDER_SRCS) -o $(WEBAUDIO_FFT_QUIC_ORDER_BIN) $(LDFLAGS); \
	./$(WEBAUDIO_FFT_QUIC_ORDER_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(RELAY_SUMMARY_AUDIT_BUDGET_EDGE_SRCS) -o $(RELAY_SUMMARY_AUDIT_BUDGET_EDGE_BIN) $(LDFLAGS); \
	./$(RELAY_SUMMARY_AUDIT_BUDGET_EDGE_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(WEBGPU_WORKGROUP_FPI_TOKENS_SRCS) -o $(WEBGPU_WORKGROUP_FPI_TOKENS_BIN) $(LDFLAGS); \
	./$(WEBGPU_WORKGROUP_FPI_TOKENS_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(LATENCY_PROTO_TIMELINE_ACTOR_EDGE_SRCS) -o $(LATENCY_PROTO_TIMELINE_ACTOR_EDGE_BIN) $(LDFLAGS); \
	./$(LATENCY_PROTO_TIMELINE_ACTOR_EDGE_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(WEBGPU_ALIGN_COLR_PALETTE_SRCS) -o $(WEBGPU_ALIGN_COLR_PALETTE_BIN) $(LDFLAGS); \
	./$(WEBGPU_ALIGN_COLR_PALETTE_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(PROXY_HEALTH_AUDIT_EXP_DIGEST_SRCS) -o $(PROXY_HEALTH_AUDIT_EXP_DIGEST_BIN) $(LDFLAGS); \
	./$(PROXY_HEALTH_AUDIT_EXP_DIGEST_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SCROLL_TIMELINE_QUIC_UDP_SRCS) -o $(SCROLL_TIMELINE_QUIC_UDP_BIN) $(LDFLAGS); \
	./$(SCROLL_TIMELINE_QUIC_UDP_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(CORE_RELAY_LAUNCHER_LEDGER_LIMITER_SRCS) -o $(CORE_RELAY_LAUNCHER_LEDGER_LIMITER_BIN) $(LDFLAGS); \
	./$(CORE_RELAY_LAUNCHER_LEDGER_LIMITER_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(VAULT_FONT_CIRCUIT_HARDENING_SRCS) -o $(VAULT_FONT_CIRCUIT_HARDENING_BIN) $(LDFLAGS); \
	./$(VAULT_FONT_CIRCUIT_HARDENING_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(WEBGPU_ICE_QUIC_STREAM_SRCS) -o $(WEBGPU_ICE_QUIC_STREAM_BIN) $(LDFLAGS); \
	./$(WEBGPU_ICE_QUIC_STREAM_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(RELAY_LAUNCHER_LEDGER_LIMITER_V2_SRCS) -o $(RELAY_LAUNCHER_LEDGER_LIMITER_V2_BIN) $(LDFLAGS); \
	./$(RELAY_LAUNCHER_LEDGER_LIMITER_V2_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(WEBGPU_SAMPLER_TLS_KEY_UPDATE_SRCS) -o $(WEBGPU_SAMPLER_TLS_KEY_UPDATE_BIN) $(LDFLAGS); \
	./$(WEBGPU_SAMPLER_TLS_KEY_UPDATE_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(VAULT_SYNC_RELAY_LAUNCHER_V2_SRCS) -o $(VAULT_SYNC_RELAY_LAUNCHER_V2_BIN) $(LDFLAGS); \
	./$(VAULT_SYNC_RELAY_LAUNCHER_V2_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(CANVAS_SHADOW_QUIC_IDLE_SRCS) -o $(CANVAS_SHADOW_QUIC_IDLE_BIN) $(LDFLAGS); \
	./$(CANVAS_SHADOW_QUIC_IDLE_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SNAPSHOT_POLICY_COLLISION_TOTP_V2_SRCS) -o $(SNAPSHOT_POLICY_COLLISION_TOTP_V2_BIN) $(LDFLAGS); \
	./$(SNAPSHOT_POLICY_COLLISION_TOTP_V2_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(ELEMENT_RENDER_HTTP3_PRIORITY_SRCS) -o $(ELEMENT_RENDER_HTTP3_PRIORITY_BIN) $(LDFLAGS); \
	./$(ELEMENT_RENDER_HTTP3_PRIORITY_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(COOKIE_SEARCH_PROBE_TAGS_V2_SRCS) -o $(COOKIE_SEARCH_PROBE_TAGS_V2_BIN) $(LDFLAGS); \
	./$(COOKIE_SEARCH_PROBE_TAGS_V2_BIN); \
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(M3_CORE_ERROR_PATHS_SRCS) -o $(M3_CORE_ERROR_PATHS_BIN) $(LDFLAGS); \
	./$(M3_CORE_ERROR_PATHS_BIN)

clean:
	rm -f $(TEST_BINS)

.PHONY: all test clean
