// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0

#include "http_server.h"
#include "crypto_vault.h"
#include "platform_compat.h"
#include "collision_audit.h"
#include "policy_engine.h"
#include "profile_ops.h"
#include "cookie_parser.h"
#include "daemon_stats.h"
#include "profile_search.h"
#include "engine_manifest.h"
#include "anchor_catalog.h"
#include "anchor_lookup.h"
#include "profile_bundle.h"
#include "capture_ops.h"
#include "audit_summary.h"
#include "snapshot_ops.h"
#include "relay_summary.h"
#include "profile_validator.h"
#include "fleet_summary.h"
#include "profile_diff.h"
#include "engine_summary.h"
#include "capture_summary.h"
#include "tag_query.h"
#include "audit_query.h"
#include "batch_status.h"
#include "export_manifest.h"
#include "anchor_compat.h"
#include "profile_naming.h"
#include "snapshot_retention.h"
#include "anchor_recommender.h"
#include "tag_catalog.h"
#include "backup_verifier.h"
#include "readiness_report.h"
#include "proxy_validator.h"
#include "anchor_stats.h"
#include "quota_guard.h"
#include "audit_export.h"
#include "profile_drift.h"
#include "proxy_rotation.h"
#include "storage_budget.h"
#include "launch_preflight.h"
#include "fleet_hygiene.h"
#include "snapshot_diff.h"
#include "anchor_matrix.h"
#include "audit_verify_report.h"
#include "profile_clone_plan.h"
#include "relay_health.h"
#include "profile_export_plan.h"
#include "fleet_timeline.h"
#include "profile_health_score.h"
#include "capture_matrix.h"
#include "tag_matrix.h"
#include "fleet_compliance.h"
#include "fleet_capacity.h"
#include "engine_matrix.h"
#include "snapshot_summary.h"
#include "vault_status.h"
#include "profile_activity.h"
#include "fleet_alerts.h"
#include "fleet_inventory.h"
#include "anchor_diversity.h"
#include "security_posture.h"
#include "memory_safety_audit.h"
#include "release_manifest.h"
#include "proxy_audit.h"
#include "profile_scorecard.h"
#include "anchor_os_summary.h"
#include "fleet_readiness_matrix.h"
#include "audit_timeline_stats.h"
#include "profile_sync_status.h"
#include "anchor_gpu_summary.h"
#include "proxy_protocol_summary.h"
#include "snapshot_age_report.h"
#include "fleet_engine_distribution.h"
#include "anchor_locale_summary.h"
#include "fleet_tag_summary.h"
#include "anchor_screen_summary.h"
#include "fleet_anchor_coverage.h"
#include "audit_actor_summary.h"
#include "fleet_proxy_health.h"
#include "anchor_cpu_summary.h"
#include "fleet_os_distribution.h"
#include "capture_os_breakdown.h"
#include "fleet_health_summary.h"
#include "vault_key_status.h"
#include "fleet_policy_audit.h"
#include "relay_latency_summary.h"
#include "fleet_snapshot_coverage.h"
#include "engine_patch_summary.h"
#include "fleet_audit_digest.h"
#include "anchor_platform_matrix.h"
#include "bundled_font_registry.h"
#include "portable_key_status.h"
#include "rfp_isolation_status.h"
#include "relay_pool_diagnostics.h"
#include "cookie_isolation_audit.h"
#include "vault_rotation_plan.h"
#include "dns_partition_audit.h"
#include "shader_coherence_status.h"
#include "storage_partition_audit.h"
#include "tls_partition_status.h"
#include "network_header_coherence.h"
#include "media_surface_isolation.h"
#include "canvas_webgpu_coherence.h"
#include "vault_zero_knowledge_audit.h"
#include "webrtc_leak_audit.h"
#include "locale_sensor_coherence.h"
#include "webcodecs_peripheral_guard.h"
#include "fpi_network_summary.h"
#include "timing_precision_audit.h"
#include "relay_circuit_isolation.h"
#include "chips_bounce_isolation.h"
#include "vault_kdf_integrity.h"
#include "font_subframe_coherence.h"
#include "network_ech_alps_status.h"
#include "audio_webauthn_guard.h"
#include "cookiestore_sync_isolation.h"
#include "webgpu_pipeline_isolation.h"
#include "letterbox_sctp_audit.h"
#include "qpack_ticket_partition.h"
#include "bfcache_ime_guard.h"
#include "svcb_grease_guard.h"
#include "broadcast_clipboard_guard.h"
#include "http2_alpn_coherence.h"
#include "pointer_viewport_guard.h"
#include "quic_grease_coherence.h"
#include "wasm_font_visibility_guard.h"
#include "quic_spinbit_settings_guard.h"
#include "dtls_relaxed_simd_audit.h"
#include "vault_key_rotation_audit.h"
#include "relay_dns_leak_guard.h"
#include "tls_keyshare_weblocks_guard.h"
#include "resize_observer_text_audit.h"
#include "privacy_sandbox_fpi_guard.h"
#include "loaf_quic_datagram_audit.h"
#include "css_media_font_synthesis_guard.h"
#include "webrtc_wasm_gc_audit.h"
#include "svg_tls_record_guard.h"
#include "webgpu_subgrid_fpi_audit.h"
#include "vault_passphrase_hygiene.h"
#include "relay_circuit_entropy_audit.h"
#include "canvas_text_metrics_guard.h"
#include "http3_qpack_entropy_audit.h"
#include "webaudio_fft_entropy_guard.h"
#include "quic_transport_order_audit.h"
#include "webgpu_workgroup_isolation_guard.h"
#include "fpi_tokens_locks_audit.h"
#include "webgpu_storage_alignment_guard.h"
#include "fonts_colr_palette_audit.h"
#include "scroll_timeline_privacy_guard.h"
#include "quic_udp_payload_audit.h"
#include "webgl2_canvas_blur_guard.h"
#include "quic_ack_fpi_audit.h"
#include "webgpu_ice_jitter_guard.h"
#include "quic_stream_fpi_audit.h"
#include "webgpu_sampler_anisotropy_guard.h"
#include "tls_key_update_fpi_audit.h"
#include "canvas_shadow_blur_guard.h"
#include "quic_idle_fpi_locks_audit.h"
#include "element_render_timing_guard.h"
#include "http3_priority_fpi_audit.h"
#include "webgl2_uniform_block_guard.h"
#include "wasm_multi_memory_fpi_audit.h"
#include "health_diagnostics.h"
#include "proxy_bulk_parser.h"
#include "proxy_probe.h"
#include "totp_rfc6238.h"
#include "sync_bundle.h"
#include "prism_cabi.h"

#include "platform_compat.h"

#if !defined(_WIN32)
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <map>
#include <sstream>
#include <thread>

namespace prismd {

namespace {

std::string ToLower(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return s;
}

std::string Trim(std::string s) {
  while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.erase(s.begin());
  while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.pop_back();
  return s;
}

std::string JsonEscape(std::string_view s) {
  std::string out;
  out.reserve(s.size() + 8);
  for (char c : s) {
    switch (c) {
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      default: out.push_back(c); break;
    }
  }
  return out;
}

std::string ExtractJsonString(const std::string& body, const std::string& key) {
  std::string pat = "\"" + key + "\"";
  auto pos = body.find(pat);
  if (pos == std::string::npos) return "";
  auto colon = body.find(':', pos + pat.size());
  if (colon == std::string::npos) return "";
  auto q1 = body.find('"', colon + 1);
  if (q1 == std::string::npos) return "";
  std::string val;
  for (std::size_t i = q1 + 1; i < body.size(); ++i) {
    if (body[i] == '\\' && i + 1 < body.size()) {
      char nxt = body[++i];
      if (nxt == 'n') val.push_back('\n');
      else if (nxt == 't') val.push_back('\t');
      else val.push_back(nxt);
    } else if (body[i] == '"') {
      return val;
    } else {
      val.push_back(body[i]);
    }
  }
  return "";
}

uint16_t ExtractJsonUint16(const std::string& body, const std::string& key) {
  std::string pat = "\"" + key + "\"";
  auto pos = body.find(pat);
  if (pos == std::string::npos) return 0;
  auto colon = body.find(':', pos + pat.size());
  if (colon == std::string::npos) return 0;
  std::size_t idx = colon + 1;
  while (idx < body.size() && (std::isspace(static_cast<unsigned char>(body[idx])) || body[idx] == '"')) {
    ++idx;
  }
  unsigned long v = std::strtoul(body.c_str() + idx, nullptr, 10);
  if (v > 65535) return 0;
  return static_cast<uint16_t>(v);
}

std::string ExtractQueryParam(const std::string& query, const std::string& key) {
  std::string pat = key + "=";
  std::size_t pos = 0;
  while (pos < query.size()) {
    auto amp = query.find('&', pos);
    std::string part = (amp == std::string::npos) ? query.substr(pos) : query.substr(pos, amp - pos);
    if (part.rfind(pat, 0) == 0) return part.substr(pat.size());
    if (amp == std::string::npos) break;
    pos = amp + 1;
  }
  return "";
}

bool IsAllowedLoopbackHost(const std::string& host_hdr) {
  if (host_hdr.empty()) return true;
  std::string h = ToLower(Trim(host_hdr));
  auto colon = h.rfind(':');
  if (colon != std::string::npos && h.find(']') == std::string::npos) {
    h = h.substr(0, colon);
  }
  return (h == "127.0.0.1" || h == "localhost" || h == "[::1]");
}

void SendHttpJson(int fd, int status, const std::string& reason, const std::string& json_body) {
  std::ostringstream resp;
  resp << "HTTP/1.1 " << status << " " << reason << "\r\n"
       << "Content-Type: application/json; charset=utf-8\r\n"
       << "Content-Length: " << json_body.size() << "\r\n"
       << "X-Prism-Daemon: prismd-cpp20\r\n"
       << "Connection: close\r\n\r\n"
       << json_body;
  std::string data = resp.str();
  const char* ptr = data.data();
  std::size_t rem = data.size();
  prismd::platform::DisableSigPipe(fd);
  while (rem > 0) {
#if defined(_WIN32)
    const int chunk = static_cast<int>(std::min<std::size_t>(rem, 1U << 20));
    const int w = ::send(static_cast<SOCKET>(fd), ptr, chunk, 0);
#else
    const ssize_t w = ::send(fd, ptr, rem, prismd::platform::kSendNoSignal);
#endif
    if (w <= 0) break;
    ptr += w;
    rem -= static_cast<std::size_t>(w);
  }
}

}  // namespace

HttpServer::HttpServer(std::string host,
                       uint16_t port,
                       ProfileStore& store,
                       ProxyRelayManager& relays,
                       ProcessLauncher& launcher,
                       DeviceCaptureStore& captures,
                       AuditLedger& ledger,
                       SnapshotStore& snapshots,
                       ProfileMetaStore& meta_store)
    : host_(std::move(host)),
      requested_port_(port),
      store_(store),
      relays_(relays),
      launcher_(launcher),
      captures_(captures),
      ledger_(ledger),
      snapshots_(snapshots),
      meta_store_(meta_store) {}

HttpServer::~HttpServer() { Stop(); }

bool HttpServer::Start() {
  if (host_ != "127.0.0.1" && host_ != "localhost") {
    std::cerr << "prismd security error: non-loopback bind refused (" << host_ << ")\n";
    return false;
  }
  listen_fd_ = static_cast<int>(::socket(AF_INET, SOCK_STREAM, 0));
  if (listen_fd_ < 0) return false;

  int opt = 1;
  ::setsockopt(listen_fd_, SOL_SOCKET, SO_REUSEADDR,
               reinterpret_cast<const char*>(&opt), sizeof(opt));

  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(requested_port_);
  ::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);

  if (::bind(listen_fd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
    prismd::platform::CloseSocket(listen_fd_);
    listen_fd_ = -1;
    return false;
  }
  if (::listen(listen_fd_, 64) < 0) {
    prismd::platform::CloseSocket(listen_fd_);
    listen_fd_ = -1;
    return false;
  }

  sockaddr_in bound{};
  socklen_t blen = sizeof(bound);
  if (::getsockname(listen_fd_, reinterpret_cast<sockaddr*>(&bound), &blen) == 0) {
    bound_port_ = ntohs(bound.sin_port);
  }
  running_.store(true);
  return true;
}

void HttpServer::Stop() {
  running_.store(false);
  if (listen_fd_ >= 0) {
#if defined(_WIN32)
    ::shutdown(static_cast<SOCKET>(listen_fd_), SD_BOTH);
#else
    ::shutdown(listen_fd_, SHUT_RDWR);
#endif
    prismd::platform::CloseSocket(listen_fd_);
    listen_fd_ = -1;
  }
}

void HttpServer::RunLoop() {
  while (running_.load()) {
    sockaddr_in cli{};
    socklen_t clen = sizeof(cli);
    int cfd = static_cast<int>(::accept(listen_fd_, reinterpret_cast<sockaddr*>(&cli), &clen));
    if (cfd < 0) {
      if (!running_.load()) break;
      continue;
    }
    std::thread(&HttpServer::HandleClient, this, cfd).detach();
  }
}

void HttpServer::HandleClient(int fd) {
  // RAII guard: every exit path (early rejects and the flattened route
  // table below) closes the accepted client socket exactly once.
  struct ClientSocketGuard {
    int fd;
    ~ClientSocketGuard() { prismd::platform::CloseSocket(fd); }
  };
  [[maybe_unused]] ClientSocketGuard client_guard{fd};

  std::string raw;
  char buf[4096];
  std::size_t header_end = std::string::npos;
  std::size_t content_length = 0;

  while (raw.size() < 524288) {
#if defined(_WIN32)
    const int n = ::recv(static_cast<SOCKET>(fd), buf, static_cast<int>(sizeof(buf)), 0);
#else
    const ssize_t n = ::recv(fd, buf, sizeof(buf), 0);
#endif
    if (n <= 0) break;
    raw.append(buf, static_cast<std::size_t>(n));
    if (header_end == std::string::npos) {
      header_end = raw.find("\r\n\r\n");
      if (header_end != std::string::npos) {
        std::istringstream hs(raw.substr(0, header_end));
        std::string line;
        while (std::getline(hs, line)) {
          auto colon = line.find(':');
          if (colon != std::string::npos) {
            if (ToLower(Trim(line.substr(0, colon))) == "content-length") {
              content_length = static_cast<std::size_t>(
                  std::strtoull(Trim(line.substr(colon + 1)).c_str(), nullptr, 10));
            }
          }
        }
      }
    }
    if (header_end != std::string::npos && raw.size() >= header_end + 4 + content_length) {
      break;
    }
  }

  if (header_end == std::string::npos) {
    return;
  }

  std::string head = raw.substr(0, header_end);
  std::string body = raw.substr(header_end + 4, content_length);

  std::istringstream hs(head);
  std::string req_line;
  std::getline(hs, req_line);
  std::istringstream rls(req_line);
  std::string method, full_target;
  rls >> method >> full_target;
  std::string path = full_target;
  std::string query_str;
  auto qmark = full_target.find('?');
  if (qmark != std::string::npos) {
    path = full_target.substr(0, qmark);
    query_str = full_target.substr(qmark + 1);
  }

  std::map<std::string, std::string> headers;
  std::string line;
  while (std::getline(hs, line)) {
    auto colon = line.find(':');
    if (colon != std::string::npos) {
      headers[ToLower(Trim(line.substr(0, colon)))] = Trim(line.substr(colon + 1));
    }
  }

  // 1. Strict Loopback Anti-DNS-Rebinding Perimeter
  if (headers.count("host") && !IsAllowedLoopbackHost(headers["host"])) {
    SendHttpJson(fd, 403, "Forbidden", "{\"error\":\"DNS-rebinding Host header blocked\"}");
    return;
  }

  // 2. Strict Anti-CSRF Perimeter
  if (headers.count("sec-fetch-site") && ToLower(headers["sec-fetch-site"]) == "cross-site") {
    SendHttpJson(fd, 403, "Forbidden", "{\"error\":\"Cross-site CSRF request blocked\"}");
    return;
  }

  // 2b. Loopback runaway-loop rate limiter (500 req/sec)
  if (!rate_limiter_.Allow(method + ":" + path)) {
    SendHttpJson(fd, 429, "Too Many Requests", "{\"error\":\"Loopback rate limit exceeded\"}");
    return;
  }

  // 3. Routes
  if (method == "GET" && path == "/api/v1/audit-logs") {
    auto tail = ledger_.Tail(50);
    std::ostringstream out;
    out << "{\"count\":" << tail.size()
        << ",\"chain_valid\":" << (ledger_.VerifyChain() ? "true" : "false")
        << ",\"entries\":[";
    for (std::size_t i = 0; i < tail.size(); ++i) {
      if (i > 0) out << ",";
      out << "{\"seq\":" << tail[i].seq
          << ",\"timestamp_utc\":\"" << JsonEscape(tail[i].timestamp_utc)
          << "\",\"event\":\"" << JsonEscape(tail[i].event)
          << "\",\"detail\":\"" << JsonEscape(tail[i].detail)
          << "\",\"hash\":\"" << JsonEscape(tail[i].hash) << "\"}";
    }
    out << "]}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "GET" && path == "/api/v1/audit-logs/verify") {
    auto rep = BuildAuditVerifyReport(ledger_);
    std::string j = AuditVerifyReportToJson(rep);
    if (!j.empty() && j.back() == '}') {
      j.pop_back();
      j += ",\"platform\":\"" + std::string(prismd::platform::PlatformName()) + "\"}";
    }
    SendHttpJson(fd, rep.chain_valid ? 200 : 409,
                 rep.chain_valid ? "OK" : "Conflict", j);
    return;
  }
  if (method == "GET" && path == "/api/v1/audit-logs/summary") {
    auto sum = SummarizeAuditLedger(ledger_);
    std::ostringstream out;
    out << "{\"total_entries\":" << sum.total_entries
        << ",\"chain_valid\":" << (sum.chain_valid ? "true" : "false")
        << ",\"latest_hash\":\"" << JsonEscape(sum.latest_hash)
        << "\",\"event_counts\":{";
    bool first = true;
    for (const auto& kv : sum.event_counts) {
      if (!first) out << ",";
      first = false;
      out << "\"" << JsonEscape(kv.first) << "\":" << kv.second;
    }
    out << "}}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "GET" && path == "/api/v1/health") {
    std::ostringstream out;
    out << "{"
        << "\"status\":\"ok\","
        << "\"daemon\":\"prismd-cpp20\","
        << "\"version\":\"0.1.0-alpha.90\","
        << "\"engine_version\":\"" << JsonEscape(prism_engine_version()) << "\","
        << "\"cpp20_modules\":" << prism_engine_module_count() << ","
        << "\"native_cpp_only\":true,"
        << "\"js_injection\":false,"
        << "\"python_runtime_required\":false,"
        << "\"active_relays\":" << relays_.ListRelays().size() << ","
        << "\"running_profiles\":" << launcher_.ListRunning().size() << ","
        << "\"stored_captures\":" << captures_.ListCaptures().size()
        << "}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "GET" && path == "/api/v1/fleet/quota") {
    auto q = CheckFleetQuota(store_, snapshots_);
    std::ostringstream out;
    out << "{\"within_quota\":" << (q.within_quota ? "true" : "false")
        << ",\"profile_count\":" << q.profile_count
        << ",\"max_profiles\":" << q.max_profiles
        << ",\"snapshot_count\":" << q.snapshot_count
        << ",\"max_snapshots\":" << q.max_snapshots
        << ",\"profile_utilization_pct\":" << q.profile_utilization_pct
        << ",\"snapshot_utilization_pct\":" << q.snapshot_utilization_pct << "}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/audio-webauthn-guard") {
    auto awg = BuildAudioWebAuthnGuardReport(store_);
    SendHttpJson(fd, 200, "OK", AudioWebAuthnGuardReportToJson(awg));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/cookiestore-sync-isolation") {
    auto csi = BuildCookieStoreSyncIsolationReport(store_);
    SendHttpJson(fd, 200, "OK", CookieStoreSyncIsolationReportToJson(csi));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/webgpu-pipeline-isolation") {
    auto wpi = BuildWebgpuPipelineIsolation(store_);
    SendHttpJson(fd, 200, "OK", WebgpuPipelineIsolationToJson(wpi));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/letterbox-sctp-audit") {
    auto lsa = BuildLetterboxSctpAudit(store_);
    SendHttpJson(fd, 200, "OK", LetterboxSctpAuditToJson(lsa));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/qpack-ticket-partition") {
    auto qtp = BuildQpackTicketPartition(store_);
    SendHttpJson(fd, 200, "OK", QpackTicketPartitionToJson(qtp));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/bfcache-ime-guard") {
    auto big = BuildBfcacheImeGuard(store_);
    SendHttpJson(fd, 200, "OK", BfcacheImeGuardToJson(big));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/svcb-grease-guard") {
    auto sgg = BuildSvcbGreaseGuard(store_);
    SendHttpJson(fd, 200, "OK", SvcbGreaseGuardToJson(sgg));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/broadcast-clipboard-guard") {
    auto bcg = BuildBroadcastClipboardGuard(store_);
    SendHttpJson(fd, 200, "OK", BroadcastClipboardGuardToJson(bcg));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/http2-alpn-coherence") {
    auto hac = BuildHttp2AlpnCoherence(store_);
    SendHttpJson(fd, 200, "OK", Http2AlpnCoherenceToJson(hac));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/pointer-viewport-guard") {
    auto pvg = BuildPointerViewportGuard(store_);
    SendHttpJson(fd, 200, "OK", PointerViewportGuardToJson(pvg));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/quic-grease-coherence") {
    auto qgc = BuildQuicGreaseCoherence(store_);
    SendHttpJson(fd, 200, "OK", QuicGreaseCoherenceToJson(qgc));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/wasm-font-visibility-guard") {
    auto wfg = BuildWasmFontVisibilityGuard(store_);
    SendHttpJson(fd, 200, "OK", WasmFontVisibilityGuardToJson(wfg));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/quic-spinbit-settings-guard") {
    auto qsg = BuildQuicSpinbitSettingsGuard(store_);
    SendHttpJson(fd, 200, "OK", QuicSpinbitSettingsGuardToJson(qsg));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/dtls-relaxed-simd-audit") {
    auto dra = BuildDtlsRelaxedSimdAudit(store_);
    SendHttpJson(fd, 200, "OK", DtlsRelaxedSimdAuditToJson(dra));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/vault-key-rotation-audit") {
    auto vkr = BuildVaultKeyRotationAudit(store_);
    SendHttpJson(fd, 200, "OK", VaultKeyRotationAuditToJson(vkr));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/relay-dns-leak-guard") {
    auto rdl = BuildRelayDnsLeakGuard(store_);
    SendHttpJson(fd, 200, "OK", RelayDnsLeakGuardToJson(rdl));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/tls-keyshare-weblocks-guard") {
    auto tkw = BuildTlsKeyshareWeblocksGuard(store_);
    SendHttpJson(fd, 200, "OK", TlsKeyshareWeblocksGuardToJson(tkw));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/resize-observer-text-audit") {
    auto rot = BuildResizeObserverTextAudit(store_);
    SendHttpJson(fd, 200, "OK", ResizeObserverTextAuditToJson(rot));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/privacy-sandbox-fpi-guard") {
    auto psf = BuildPrivacySandboxFpiGuard(store_);
    SendHttpJson(fd, 200, "OK", PrivacySandboxFpiGuardToJson(psf));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/loaf-quic-datagram-audit") {
    auto lqd = BuildLoafQuicDatagramAudit(store_);
    SendHttpJson(fd, 200, "OK", LoafQuicDatagramAuditToJson(lqd));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/css-media-font-synthesis-guard") {
    auto cmf = BuildCssMediaFontSynthesisGuard(store_);
    SendHttpJson(fd, 200, "OK", CssMediaFontSynthesisGuardToJson(cmf));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/webrtc-wasm-gc-audit") {
    auto wwg = BuildWebRtcWasmGcAudit(store_);
    SendHttpJson(fd, 200, "OK", WebRtcWasmGcAuditToJson(wwg));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/svg-tls-record-guard") {
    auto stg = BuildSvgTlsRecordGuard(store_);
    SendHttpJson(fd, 200, "OK", SvgTlsRecordGuardToJson(stg));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/webgpu-subgrid-fpi-audit") {
    auto wsf = BuildWebGpuSubgridFpiAudit(store_);
    SendHttpJson(fd, 200, "OK", WebGpuSubgridFpiAuditToJson(wsf));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/vault-passphrase-hygiene") {
    auto vph = BuildVaultPassphraseHygiene(store_);
    SendHttpJson(fd, 200, "OK", VaultPassphraseHygieneToJson(vph));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/relay-circuit-entropy-audit") {
    auto rce = BuildRelayCircuitEntropyAudit(store_);
    SendHttpJson(fd, 200, "OK", RelayCircuitEntropyAuditToJson(rce));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/canvas-text-metrics-guard") {
    auto ctm = BuildCanvasTextMetricsGuard(store_);
    SendHttpJson(fd, 200, "OK", CanvasTextMetricsGuardToJson(ctm));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/http3-qpack-entropy-audit") {
    auto h3q = BuildHttp3QpackEntropyAudit(store_);
    SendHttpJson(fd, 200, "OK", Http3QpackEntropyAuditToJson(h3q));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/webaudio-fft-entropy-guard") {
    auto wfg = BuildWebAudioFftEntropyGuard(store_);
    SendHttpJson(fd, 200, "OK", WebAudioFftEntropyGuardToJson(wfg));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/quic-transport-order-audit") {
    auto qto = BuildQuicTransportOrderAudit(store_);
    SendHttpJson(fd, 200, "OK", QuicTransportOrderAuditToJson(qto));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/webgpu-workgroup-isolation-guard") {
    auto wwi = BuildWebGpuWorkgroupIsolationGuard(store_);
    SendHttpJson(fd, 200, "OK", WebGpuWorkgroupIsolationGuardToJson(wwi));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/fpi-tokens-locks-audit") {
    auto ftl = BuildFpiTokensLocksAudit(store_);
    SendHttpJson(fd, 200, "OK", FpiTokensLocksAuditToJson(ftl));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/webgpu-storage-alignment-guard") {
    auto wsa = BuildWebGpuStorageAlignmentGuard(store_);
    SendHttpJson(fd, 200, "OK", WebGpuStorageAlignmentGuardToJson(wsa));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/fonts-colr-palette-audit") {
    auto fcp = BuildFontsColrPaletteAudit(store_);
    SendHttpJson(fd, 200, "OK", FontsColrPaletteAuditToJson(fcp));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/scroll-timeline-privacy-guard") {
    auto stp = BuildScrollTimelinePrivacyGuard(store_);
    SendHttpJson(fd, 200, "OK", ScrollTimelinePrivacyGuardToJson(stp));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/quic-udp-payload-audit") {
    auto qup = BuildQuicUdpPayloadAudit(store_);
    SendHttpJson(fd, 200, "OK", QuicUdpPayloadAuditToJson(qup));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/webgl2-canvas-blur-guard") {
    auto wcb = BuildWebGl2CanvasBlurGuard(store_);
    SendHttpJson(fd, 200, "OK", WebGl2CanvasBlurGuardToJson(wcb));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/quic-ack-fpi-audit") {
    auto qaf = BuildQuicAckFpiAudit(store_);
    SendHttpJson(fd, 200, "OK", QuicAckFpiAuditToJson(qaf));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/webgpu-ice-jitter-guard") {
    auto wig = BuildWebGpuIceJitterGuard(store_);
    SendHttpJson(fd, 200, "OK", WebGpuIceJitterGuardToJson(wig));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/quic-stream-fpi-audit") {
    auto qsf = BuildQuicStreamFpiAudit(store_);
    SendHttpJson(fd, 200, "OK", QuicStreamFpiAuditToJson(qsf));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/webgpu-sampler-anisotropy-guard") {
    auto wsa = BuildWebGpuSamplerAnisotropyGuard(store_.ListProfiles());
    SendHttpJson(fd, 200, "OK", WebGpuSamplerAnisotropyGuardToJson(wsa));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/tls-key-update-fpi-audit") {
    auto tku = BuildTlsKeyUpdateFpiAudit(store_.ListProfiles());
    SendHttpJson(fd, 200, "OK", TlsKeyUpdateFpiAuditToJson(tku));
    return;
  }
  if (path == "/api/v1/privacy/canvas-shadow-blur-guard") {
    if (method != "GET") {
      SendHttpJson(fd, 405, "Method Not Allowed",
                   "{\"error\":\"Method not allowed; use GET\"}");
    } else {
      auto csb = BuildCanvasShadowBlurGuard(store_.ListProfiles());
      SendHttpJson(fd, 200, "OK", CanvasShadowBlurGuardToJson(csb));
    }
    return;
  }
  if (path == "/api/v1/privacy/quic-idle-fpi-locks-audit") {
    if (method != "GET") {
      SendHttpJson(fd, 405, "Method Not Allowed",
                   "{\"error\":\"Method not allowed; use GET\"}");
    } else {
      auto qil = BuildQuicIdleFpiLocksAudit(store_.ListProfiles());
      SendHttpJson(fd, 200, "OK", QuicIdleFpiLocksAuditToJson(qil));
    }
    return;
  }
  if (path == "/api/v1/privacy/element-render-timing-guard") {
    if (method != "GET") {
      SendHttpJson(fd, 405, "Method Not Allowed",
                   "{\"error\":\"Method not allowed; use GET\"}");
    } else {
      auto ert = BuildElementRenderTimingGuard(store_.ListProfiles());
      SendHttpJson(fd, 200, "OK", ElementRenderTimingGuardToJson(ert));
    }
    return;
  }
  if (path == "/api/v1/privacy/http3-priority-fpi-audit") {
    if (method != "GET") {
      SendHttpJson(fd, 405, "Method Not Allowed",
                   "{\"error\":\"Method not allowed; use GET\"}");
    } else {
      auto h3p = BuildHttp3PriorityFpiAudit(store_.ListProfiles());
      SendHttpJson(fd, 200, "OK", Http3PriorityFpiAuditToJson(h3p));
    }
    return;
  }
  if (path == "/api/v1/privacy/webgl2-uniform-block-guard") {
    if (method != "GET") {
      SendHttpJson(fd, 405, "Method Not Allowed",
                   "{\"error\":\"Method not allowed; use GET\"}");
    } else {
      auto wub = BuildWebGl2UniformBlockGuard(store_.ListProfiles());
      SendHttpJson(fd, 200, "OK", WebGl2UniformBlockGuardToJson(wub));
    }
    return;
  }
  if (path == "/api/v1/privacy/wasm-multi-memory-fpi-audit") {
    if (method != "GET") {
      SendHttpJson(fd, 405, "Method Not Allowed",
                   "{\"error\":\"Method not allowed; use GET\"}");
    } else {
      auto wmm = BuildWasmMultiMemoryFpiAudit(store_.ListProfiles());
      SendHttpJson(fd, 200, "OK", WasmMultiMemoryFpiAuditToJson(wmm));
    }
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/font-subframe-coherence") {
    auto fsc = BuildFontSubframeCoherenceReport(store_);
    SendHttpJson(fd, 200, "OK", FontSubframeCoherenceReportToJson(fsc));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/network-ech-alps-status") {
    auto eas = BuildNetworkEchAlpsStatus(store_);
    SendHttpJson(fd, 200, "OK", NetworkEchAlpsStatusToJson(eas));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/chips-bounce-isolation") {
    auto cbi = BuildChipsBounceIsolationReport(store_);
    SendHttpJson(fd, 200, "OK", ChipsBounceIsolationReportToJson(cbi));
    return;
  }
  if (method == "GET" && path == "/api/v1/vault/kdf-integrity") {
    auto vki = BuildVaultKdfIntegrityReport(store_);
    SendHttpJson(fd, 200, "OK", VaultKdfIntegrityReportToJson(vki));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/timing-precision-audit") {
    auto tpa = BuildTimingPrecisionAudit(store_);
    SendHttpJson(fd, 200, "OK", TimingPrecisionAuditToJson(tpa));
    return;
  }
  if (method == "GET" && path == "/api/v1/relays/circuit-isolation") {
    auto rci = BuildRelayCircuitIsolationReport(store_);
    SendHttpJson(fd, 200, "OK", RelayCircuitIsolationReportToJson(rci));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/webcodecs-peripheral-guard") {
    auto wpg = BuildWebCodecsPeripheralGuard(store_);
    SendHttpJson(fd, 200, "OK", WebCodecsPeripheralGuardToJson(wpg));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/fpi-network-summary") {
    auto fns = BuildFpiNetworkSummary(store_, relays_);
    SendHttpJson(fd, 200, "OK", FpiNetworkSummaryToJson(fns));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/webrtc-leak-audit") {
    auto wla = BuildWebRtcLeakAudit(store_, relays_);
    SendHttpJson(fd, 200, "OK", WebRtcLeakAuditToJson(wla));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/locale-sensor-coherence") {
    auto lsc = BuildLocaleSensorCoherence(store_);
    SendHttpJson(fd, 200, "OK", LocaleSensorCoherenceToJson(lsc));
    return;
  }
  if (method == "GET" && path == "/api/v1/engine/canvas-webgpu-coherence") {
    auto cwc = BuildCanvasWebGpuCoherence(store_);
    SendHttpJson(fd, 200, "OK", CanvasWebGpuCoherenceToJson(cwc));
    return;
  }
  if (method == "GET" && path == "/api/v1/vault/zero-knowledge-audit") {
    auto zka = BuildVaultZeroKnowledgeAudit(store_, snapshots_);
    SendHttpJson(fd, 200, "OK", VaultZeroKnowledgeAuditToJson(zka));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/network-header-coherence") {
    auto nhc = BuildNetworkHeaderCoherence(store_);
    SendHttpJson(fd, 200, "OK", NetworkHeaderCoherenceToJson(nhc));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/media-surface-isolation") {
    auto msi = BuildMediaSurfaceIsolation(store_);
    SendHttpJson(fd, 200, "OK", MediaSurfaceIsolationToJson(msi));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/storage-partition-audit") {
    auto spa = BuildStoragePartitionAudit(store_);
    SendHttpJson(fd, 200, "OK", StoragePartitionAuditToJson(spa));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/tls-partition-status") {
    auto tps = BuildTlsPartitionStatus(store_, relays_);
    SendHttpJson(fd, 200, "OK", TlsPartitionStatusToJson(tps));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/dns-partition-audit") {
    auto dpa = BuildDnsPartitionAudit(store_, relays_);
    SendHttpJson(fd, 200, "OK", DnsPartitionAuditToJson(dpa));
    return;
  }
  if (method == "GET" && path == "/api/v1/engine/shader-coherence-status") {
    auto scs = BuildShaderCoherenceStatus(
        store_, LoadBuiltinAnchors("tools/capture/samples"));
    SendHttpJson(fd, 200, "OK", ShaderCoherenceStatusToJson(scs));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/cookie-isolation-audit") {
    auto cia = BuildCookieIsolationAudit(store_);
    SendHttpJson(fd, 200, "OK", CookieIsolationAuditToJson(cia));
    return;
  }
  if (method == "GET" && path == "/api/v1/vault/rotation-plan") {
    auto vrp = BuildVaultRotationPlan(store_, snapshots_);
    SendHttpJson(fd, 200, "OK", VaultRotationPlanToJson(vrp));
    return;
  }
  if (method == "GET" && path == "/api/v1/privacy/rfp-isolation-status") {
    auto rfp = BuildRfpIsolationStatus(store_);
    SendHttpJson(fd, 200, "OK", RfpIsolationStatusToJson(rfp));
    return;
  }
  if (method == "GET" && path == "/api/v1/relays/pool-diagnostics") {
    auto rpd = BuildRelayPoolDiagnostics(store_, relays_);
    SendHttpJson(fd, 200, "OK", RelayPoolDiagnosticsToJson(rpd));
    return;
  }
  if (method == "GET" && path == "/api/v1/fonts/registry-status") {
    auto fs = BuildBundledFontRegistryStatus("assets/fonts");
    SendHttpJson(fd, 200, "OK", BundledFontRegistryStatusToJson(fs));
    return;
  }
  if (method == "GET" && path == "/api/v1/vault/portable-key-status") {
    auto pk = BuildPortableKeyStatus(store_, snapshots_);
    SendHttpJson(fd, 200, "OK", PortableKeyStatusToJson(pk));
    return;
  }
  if (method == "GET" && path == "/api/v1/fleet/audit-digest") {
    auto ad = BuildFleetAuditDigest(ledger_, store_);
    SendHttpJson(fd, 200, "OK", FleetAuditDigestToJson(ad));
    return;
  }
  if (method == "GET" && path == "/api/v1/anchors/platform-matrix") {
    auto pm = BuildAnchorPlatformMatrix(
        LoadBuiltinAnchors("tools/capture/samples"));
    SendHttpJson(fd, 200, "OK", AnchorPlatformMatrixToJson(pm));
    return;
  }
  if (method == "GET" && path == "/api/v1/fleet/snapshot-coverage") {
    auto sc = BuildFleetSnapshotCoverage(store_, snapshots_);
    SendHttpJson(fd, 200, "OK", FleetSnapshotCoverageToJson(sc));
    return;
  }
  if (method == "GET" && path == "/api/v1/engines/patch-summary") {
    auto ps = BuildEnginePatchSummary("engine");
    SendHttpJson(fd, 200, "OK", EnginePatchSummaryToJson(ps));
    return;
  }
  if (method == "GET" && path == "/api/v1/fleet/policy-audit") {
    auto pa = BuildFleetPolicyAudit(
        store_, LoadBuiltinAnchors("tools/capture/samples"));
    SendHttpJson(fd, 200, "OK", FleetPolicyAuditToJson(pa));
    return;
  }
  if (method == "GET" && path == "/api/v1/proxies/latency-summary") {
    auto rl = BuildRelayLatencySummary(store_, relays_);
    SendHttpJson(fd, 200, "OK", RelayLatencySummaryToJson(rl));
    return;
  }
  if (method == "GET" && path == "/api/v1/fleet/health-summary") {
    auto fhs = BuildFleetHealthSummary(
        store_, snapshots_, relays_, LoadBuiltinAnchors("tools/capture/samples"));
    SendHttpJson(fd, 200, "OK", FleetHealthSummaryToJson(fhs));
    return;
  }
  if (method == "GET" && path == "/api/v1/vault/key-status") {
    auto vk = BuildVaultKeyStatus(store_, snapshots_, store_.data_dir().string());
    SendHttpJson(fd, 200, "OK", VaultKeyStatusToJson(vk));
    return;
  }
  if (method == "GET" && path == "/api/v1/fleet/os-distribution") {
    auto osd = BuildFleetOsDistribution(
        store_, LoadBuiltinAnchors("tools/capture/samples"));
    SendHttpJson(fd, 200, "OK", FleetOsDistributionToJson(osd));
    return;
  }
  if (method == "GET" && path == "/api/v1/captures/os-breakdown") {
    auto cap = BuildCaptureOsBreakdown(
        LoadBuiltinAnchors("tools/capture/samples"));
    SendHttpJson(fd, 200, "OK", CaptureOsBreakdownToJson(cap));
    return;
  }
  if (method == "GET" && path == "/api/v1/fleet/proxy-health") {
    auto ph = BuildFleetProxyHealth(store_, relays_);
    SendHttpJson(fd, 200, "OK", FleetProxyHealthToJson(ph));
    return;
  }
  if (method == "GET" && path == "/api/v1/anchors/cpu-summary") {
    auto cpu = BuildAnchorCpuSummary(
        LoadBuiltinAnchors("tools/capture/samples"));
    SendHttpJson(fd, 200, "OK", AnchorCpuSummaryToJson(cpu));
    return;
  }
  if (method == "GET" && path == "/api/v1/fleet/anchor-coverage") {
    auto cov = BuildFleetAnchorCoverage(
        store_, LoadBuiltinAnchors("tools/capture/samples"));
    SendHttpJson(fd, 200, "OK", FleetAnchorCoverageToJson(cov));
    return;
  }
  if (method == "GET" && path == "/api/v1/audit-logs/actors") {
    auto act = BuildAuditActorSummary(ledger_);
    SendHttpJson(fd, 200, "OK", AuditActorSummaryToJson(act));
    return;
  }
  if (method == "GET" && path == "/api/v1/fleet/tag-summary") {
    auto ts = BuildFleetTagSummary(store_, meta_store_);
    SendHttpJson(fd, 200, "OK", FleetTagSummaryToJson(ts));
    return;
  }
  if (method == "GET" && path == "/api/v1/anchors/screen-summary") {
    auto sc = BuildAnchorScreenSummary(
        LoadBuiltinAnchors("tools/capture/samples"));
    SendHttpJson(fd, 200, "OK", AnchorScreenSummaryToJson(sc));
    return;
  }
  if (method == "GET" && path == "/api/v1/fleet/engine-distribution") {
    auto dist = BuildFleetEngineDistribution(store_);
    SendHttpJson(fd, 200, "OK", FleetEngineDistributionToJson(dist));
    return;
  }
  if (method == "GET" && path == "/api/v1/anchors/locale-summary") {
    auto loc = BuildAnchorLocaleSummary(
        LoadBuiltinAnchors("tools/capture/samples"));
    SendHttpJson(fd, 200, "OK", AnchorLocaleSummaryToJson(loc));
    return;
  }
  if (method == "GET" && path == "/api/v1/proxies/protocol-summary") {
    auto ps = BuildProxyProtocolSummary(store_, relays_);
    SendHttpJson(fd, 200, "OK", ProxyProtocolSummaryToJson(ps));
    return;
  }
  if (method == "GET" && path == "/api/v1/snapshots/age-report") {
    auto rep = BuildSnapshotAgeReport(store_, snapshots_);
    SendHttpJson(fd, 200, "OK", SnapshotAgeReportToJson(rep));
    return;
  }
  if (method == "GET" && path == "/api/v1/fleet/sync-status") {
    auto st = BuildFleetSyncStatus(store_, snapshots_, ledger_);
    SendHttpJson(fd, 200, "OK", FleetSyncStatusToJson(st));
    return;
  }
  if (method == "GET" && path == "/api/v1/anchors/gpu-summary") {
    auto gpu = prism::daemon::BuildAnchorGpuSummary(
        LoadBuiltinAnchors("tools/capture/samples"));
    SendHttpJson(fd, 200, "OK", prism::daemon::AnchorGpuSummaryToJson(gpu));
    return;
  }
  if (method == "GET" && path == "/api/v1/fleet/readiness-matrix") {
    auto mat = BuildFleetReadinessMatrix(store_, relays_,
                                         LoadBuiltinAnchors("tools/capture/samples"));
    SendHttpJson(fd, 200, "OK", FleetReadinessMatrixToJson(mat));
    return;
  }
  if (method == "GET" && path == "/api/v1/audit-logs/stats") {
    auto stats = ComputeAuditTimelineStats(ledger_);
    SendHttpJson(fd, 200, "OK", AuditTimelineStatsToJson(stats));
    return;
  }
  if (method == "GET" && path == "/api/v1/fleet/scorecard") {
    auto card = BuildFleetScorecard(store_, snapshots_, relays_,
                                    LoadBuiltinAnchors("tools/capture/samples"));
    SendHttpJson(fd, 200, "OK", FleetScorecardToJson(card));
    return;
  }
  if (method == "GET" && path == "/api/v1/anchors/os-summary") {
    auto sum = BuildAnchorOsSummary(LoadBuiltinAnchors("tools/capture/samples"));
    SendHttpJson(fd, 200, "OK", AnchorOsSummaryToJson(sum));
    return;
  }
  if (method == "GET" && path == "/api/v1/system/manifest") {
    auto man = BuildDaemonReleaseManifest("0.1.0-alpha.90", store_, snapshots_, relays_,
                                          ledger_, LoadBuiltinAnchors("tools/capture/samples"));
    SendHttpJson(fd, 200, "OK", DaemonReleaseManifestToJson(man));
    return;
  }
  if (method == "GET" && path == "/api/v1/proxies/audit") {
    auto aud = AuditProxyCoverage(store_, relays_);
    SendHttpJson(fd, 200, "OK", ProxyCoverageAuditToJson(aud));
    return;
  }
  if (method == "GET" && path == "/api/v1/security/posture") {
    auto rep = EvaluateSecurityPosture(store_, relays_, ledger_, store_.data_dir());
    SendHttpJson(fd, 200, "OK", SecurityPostureToJson(rep));
    return;
  }
  if (method == "GET" && path == "/api/v1/diagnostics/safety") {
    auto rep = BuildMemorySafetyAudit(store_, snapshots_, relays_);
    SendHttpJson(fd, 200, "OK", MemorySafetyAuditToJson(rep));
    return;
  }
  if (method == "GET" && path == "/api/v1/fleet/inventory") {
    auto rep = BuildFleetInventory(store_, snapshots_, relays_, meta_store_,
                                   LoadBuiltinAnchors("tools/capture/samples"));
    SendHttpJson(fd, 200, "OK", FleetInventoryToJson(rep));
    return;
  }
  if (method == "GET" && path == "/api/v1/anchors/diversity") {
    auto rep = ComputeAnchorDiversity(store_.ListProfiles(),
                                      LoadBuiltinAnchors("tools/capture/samples"));
    SendHttpJson(fd, 200, "OK", AnchorDiversityToJson(rep));
    return;
  }
  if (method == "GET" && path == "/api/v1/fleet/alerts") {
    auto rep = EvaluateFleetAlerts(store_, snapshots_, relays_, ledger_,
                                   LoadBuiltinAnchors("tools/capture/samples"));
    SendHttpJson(fd, 200, "OK", FleetAlertsToJson(rep));
    return;
  }
  if (method == "GET" && path == "/api/v1/snapshots/summary") {
    auto sum = SummarizeFleetSnapshots(store_, snapshots_);
    SendHttpJson(fd, 200, "OK", SnapshotSummaryToJson(sum));
    return;
  }
  if (method == "GET" && path == "/api/v1/vault/status") {
    auto rep = InspectVaultStatus(store_.data_dir());
    SendHttpJson(fd, 200, "OK", VaultStatusToJson(rep));
    return;
  }
  if (method == "GET" && path == "/api/v1/fleet/capacity") {
    std::size_t max_p = 250;
    std::size_t max_r = 100;
    std::string mp_str = ExtractQueryParam(query_str, "max_profiles");
    std::string mr_str = ExtractQueryParam(query_str, "max_relays");
    if (!mp_str.empty()) {
      try {
        long long v = std::stoll(mp_str);
        if (v >= 0 && v <= 1000000) max_p = static_cast<std::size_t>(v);
      } catch (...) {
      }
    }
    if (!mr_str.empty()) {
      try {
        long long v = std::stoll(mr_str);
        if (v >= 0 && v <= 1000000) max_r = static_cast<std::size_t>(v);
      } catch (...) {
      }
    }
    auto rep = ComputeFleetCapacity(store_, snapshots_, relays_,
                                    LoadBuiltinAnchors("tools/capture/samples"),
                                    max_p, max_r);
    SendHttpJson(fd, 200, "OK", FleetCapacityToJson(rep));
    return;
  }
  if (method == "GET" && path == "/api/v1/engines/matrix") {
    auto mat = BuildEngineProfileMatrix(store_);
    SendHttpJson(fd, 200, "OK", EngineProfileMatrixToJson(mat));
    return;
  }
  if (method == "GET" && path == "/api/v1/tags/matrix") {
    auto mat = BuildTagUsageMatrix(store_.ListProfiles(), meta_store_);
    SendHttpJson(fd, 200, "OK", TagUsageMatrixToJson(mat));
    return;
  }
  if (method == "GET" && path == "/api/v1/fleet/compliance") {
    auto rep = EvaluateFleetCompliance(store_.ListProfiles(),
                                       LoadBuiltinAnchors("tools/capture/samples"),
                                       relays_.ListRelays(),
                                       ledger_.VerifyChain());
    SendHttpJson(fd, 200, "OK", FleetComplianceToJson(rep));
    return;
  }
  if (method == "GET" && path == "/api/v1/captures/matrix") {
    auto mat = BuildCaptureMatrix(LoadBuiltinAnchors("tools/capture/samples"));
    SendHttpJson(fd, 200, "OK", CaptureMatrixToJson(mat));
    return;
  }
  if (method == "GET" && path == "/api/v1/anchors/matrix") {
    auto mat = BuildAnchorCoverageMatrix(LoadBuiltinAnchors("tools/capture/samples"),
                                         store_.ListProfiles());
    SendHttpJson(fd, 200, "OK", AnchorCoverageMatrixToJson(mat));
    return;
  }
  if (method == "GET" && path == "/api/v1/fleet/timeline") {
    std::size_t lim = 50;
    std::string l_str = ExtractQueryParam(query_str, "limit");
    if (!l_str.empty()) {
      try {
        long long v = std::stoll(l_str);
        if (v >= 0 && v <= 10000) lim = static_cast<std::size_t>(v);
      } catch (...) {
      }
    }
    auto rep = BuildFleetTimeline(ledger_, lim);
    SendHttpJson(fd, 200, "OK", FleetTimelineToJson(rep));
    return;
  }
  if (method == "GET" && path == "/api/v1/fleet/hygiene") {
    auto rep = ComputeFleetHygieneScore(store_.ListProfiles(),
                                        LoadBuiltinAnchors("tools/capture/samples"),
                                        relays_.ListRelays(),
                                        ledger_.VerifyChain());
    SendHttpJson(fd, 200, "OK", FleetHygieneToJson(rep));
    return;
  }
  if (method == "GET" && path == "/api/v1/storage/budget") {
    std::uint64_t budget = 536870912ULL;
    std::string b_str = ExtractQueryParam(query_str, "budget_bytes");
    if (!b_str.empty()) {
      try {
        budget = std::stoull(b_str);
      } catch (...) {
      }
    }
    auto rep = ComputeStorageBudget(store_.data_dir(), store_, snapshots_, budget);
    SendHttpJson(fd, 200, "OK", StorageBudgetToJson(rep));
    return;
  }
  if (method == "GET" && path == "/api/v1/audit-logs/export") {
    auto ex = ExportAuditNdjson(ledger_, 500);
    std::ostringstream out;
    out << "{\"entry_count\":" << ex.entry_count
        << ",\"chain_valid\":" << (ex.chain_valid ? "true" : "false")
        << ",\"sha256\":\"" << JsonEscape(ex.sha256)
        << "\",\"ndjson\":\"" << JsonEscape(ex.ndjson) << "\"}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "POST" && path == "/api/v1/proxies/validate") {
    std::string raw_url = ExtractJsonString(body, "url");
    auto res = ValidateProxyUrl(raw_url);
    std::ostringstream out;
    out << "{\"valid\":" << (res.valid ? "true" : "false")
        << ",\"scheme\":\"" << JsonEscape(res.scheme)
        << "\",\"host\":\"" << JsonEscape(res.host)
        << "\",\"port\":" << res.port
        << ",\"has_auth\":" << (res.has_auth ? "true" : "false")
        << ",\"error\":\"" << JsonEscape(res.error) << "\"}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "GET" && path == "/api/v1/anchors/stats") {
    auto st = SummarizeAnchors(LoadBuiltinAnchors("tools/capture/samples"));
    std::ostringstream out;
    out << "{\"total_anchors\":" << st.total_anchors
        << ",\"unique_timezones\":" << st.unique_timezones
        << ",\"by_os_family\":{";
    bool first = true;
    for (const auto& kv : st.by_os_family) {
      if (!first) out << ",";
      first = false;
      out << "\"" << JsonEscape(kv.first) << "\":" << kv.second;
    }
    out << "}}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "GET" && path == "/api/v1/readiness") {
    auto rep = BuildReadinessReport(store_, ledger_, captures_, LoadBuiltinAnchors("tools/capture/samples"));
    std::ostringstream out;
    out << "{\"ready\":" << (rep.ready ? "true" : "false")
        << ",\"audit_chain_valid\":" << (rep.audit_chain_valid ? "true" : "false")
        << ",\"engine_count\":" << rep.engine_count
        << ",\"valid_engine_count\":" << rep.valid_engine_count
        << ",\"profile_count\":" << rep.profile_count
        << ",\"capture_count\":" << rep.capture_count
        << ",\"anchor_count\":" << rep.anchor_count
        << ",\"issues\":[";
    for (std::size_t i = 0; i < rep.issues.size(); ++i) {
      if (i > 0) out << ",";
      out << "\"" << JsonEscape(rep.issues[i]) << "\"";
    }
    out << "]}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "POST" && path == "/api/v1/bundles/verify") {
    std::string bjson = ExtractJsonString(body, "bundle_json");
    std::string expected = ExtractJsonString(body, "expected_sha256");
    auto res = VerifyProfileBundleDigest(bjson, expected);
    std::ostringstream out;
    out << "{\"valid\":" << (res.valid ? "true" : "false")
        << ",\"computed_sha256\":\"" << JsonEscape(res.computed_sha256)
        << "\",\"expected_sha256\":\"" << JsonEscape(res.expected_sha256)
        << "\",\"byte_length\":" << res.byte_length << "}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "GET" && path == "/api/v1/anchors/recommend") {
    std::string osf = ExtractQueryParam(query_str, "os");
    std::string gpu = ExtractQueryParam(query_str, "gpu");
    std::string lim_str = ExtractQueryParam(query_str, "limit");
    std::size_t lim = 5;
    if (!lim_str.empty()) {
      long parsed = std::strtol(lim_str.c_str(), nullptr, 10);
      lim = (parsed <= 0) ? 5 : static_cast<std::size_t>(parsed);
    }
    auto recs = RecommendAnchors(LoadBuiltinAnchors("tools/capture/samples"), osf, gpu, lim);
    std::ostringstream out;
    out << "{\"count\":" << recs.size() << ",\"anchors\":[";
    for (std::size_t i = 0; i < recs.size(); ++i) {
      if (i > 0) out << ",";
      out << "{\"anchor_id\":\"" << JsonEscape(recs[i].anchor_id)
          << "\",\"os_family\":\"" << JsonEscape(recs[i].os_family)
          << "\",\"gpu_renderer\":\"" << JsonEscape(recs[i].gpu_renderer)
          << "\",\"timezone\":\"" << JsonEscape(recs[i].timezone) << "\"}";
    }
    out << "]}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "GET" && path == "/api/v1/tags/catalog") {
    auto cat = BuildTagCatalog(store_, meta_store_);
    std::ostringstream out;
    out << "{\"total_profiles_with_meta\":" << cat.total_profiles_with_meta
        << ",\"tag_counts\":{";
    bool first = true;
    for (const auto& kv : cat.tag_counts) {
      if (!first) out << ",";
      first = false;
      out << "\"" << JsonEscape(kv.first) << "\":" << kv.second;
    }
    out << "},\"group_counts\":{";
    first = true;
    for (const auto& kv : cat.group_counts) {
      if (!first) out << ",";
      first = false;
      out << "\"" << JsonEscape(kv.first) << "\":" << kv.second;
    }
    out << "}}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "GET" && path == "/api/v1/profiles/check-name") {
    std::string proposed = ExtractQueryParam(query_str, "name");
    auto res = CheckProfileName(store_, proposed);
    std::ostringstream out;
    out << "{\"valid\":" << (res.valid ? "true" : "false")
        << ",\"available\":" << (res.available ? "true" : "false")
        << ",\"normalized_name\":\"" << JsonEscape(res.normalized_name)
        << "\",\"slug\":\"" << JsonEscape(res.slug)
        << "\",\"reason\":\"" << JsonEscape(res.reason) << "\"}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "GET" && path.rfind("/api/v1/profiles/", 0) == 0 &&
             path.size() > std::strlen("/api/v1/profiles/") + std::strlen("/snapshots/diff") &&
             path.substr(path.size() - std::strlen("/snapshots/diff")) == "/snapshots/diff") {
    std::string pid = path.substr(
        std::strlen("/api/v1/profiles/"),
        path.size() - std::strlen("/api/v1/profiles/") - std::strlen("/snapshots/diff"));
    std::string snap_a = ExtractQueryParam(query_str, "a");
    std::string snap_b = ExtractQueryParam(query_str, "b");
    if (snap_a.empty() || snap_b.empty()) {
      SendHttpJson(fd, 400, "Bad Request", "{\"error\":\"Missing query parameters a and b\"}");
    } else if (!store_.GetProfile(pid)) {
      SendHttpJson(fd, 404, "Not Found", "{\"error\":\"Profile not found\"}");
    } else {
      auto list = snapshots_.ListSnapshots(pid);
      std::optional<SnapshotRecord> rec_a;
      std::optional<SnapshotRecord> rec_b;
      for (const auto& s : list) {
        if (s.snapshot_id == snap_a) rec_a = s;
        if (s.snapshot_id == snap_b) rec_b = s;
      }
      if (!rec_a || !rec_b) {
        SendHttpJson(fd, 404, "Not Found", "{\"error\":\"One or both snapshots not found\"}");
      } else {
        auto diff = CompareSnapshots(*rec_a, *rec_b);
        SendHttpJson(fd, 200, "OK", SnapshotDiffToJson(diff));
      }
    }
    return;
  }
  if (method == "GET" && path.rfind("/api/v1/profiles/", 0) == 0 &&
             path.size() > std::strlen("/api/v1/profiles/") + std::strlen("/snapshots/retention-plan") &&
             path.substr(path.size() - std::strlen("/snapshots/retention-plan")) == "/snapshots/retention-plan") {
    std::string pid = path.substr(
        std::strlen("/api/v1/profiles/"),
        path.size() - std::strlen("/api/v1/profiles/") - std::strlen("/snapshots/retention-plan"));
    if (!store_.GetProfile(pid)) {
      SendHttpJson(fd, 404, "Not Found", "{\"error\":\"Profile not found\"}");
    } else {
      std::string keep_str = ExtractQueryParam(query_str, "keep");
      std::size_t keep_n = 5;
      if (!keep_str.empty()) {
        long parsed = std::strtol(keep_str.c_str(), nullptr, 10);
        keep_n = (parsed < 0) ? 0 : static_cast<std::size_t>(parsed);
      }
      auto plan = PlanSnapshotRetention(snapshots_, pid, keep_n);
      std::ostringstream out;
      out << "{\"profile_id\":\"" << JsonEscape(plan.profile_id)
          << "\",\"total_snapshots\":" << plan.total_snapshots
          << ",\"keep_count\":" << plan.keep_count
          << ",\"prune_count\":" << plan.prune_count
          << ",\"prune_snapshot_ids\":[";
      for (std::size_t i = 0; i < plan.prune_snapshot_ids.size(); ++i) {
        if (i > 0) out << ",";
        out << "\"" << JsonEscape(plan.prune_snapshot_ids[i]) << "\"";
      }
      out << "]}";
      SendHttpJson(fd, 200, "OK", out.str());
    }
    return;
  }
  if (method == "GET" && path == "/api/v1/export/manifest") {
    auto mf = BuildExportManifest(store_, snapshots_, captures_);
    std::ostringstream out;
    out << "{\"schema_version\":\"" << JsonEscape(mf.schema_version)
        << "\",\"profile_count\":" << mf.profile_count
        << ",\"snapshot_count\":" << mf.snapshot_count
        << ",\"capture_count\":" << mf.capture_count
        << ",\"manifest_sha256\":\"" << JsonEscape(mf.manifest_sha256) << "\"}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "GET" && path == "/api/v1/anchors/compat") {
    std::string aid = ExtractQueryParam(query_str, "anchor_id");
    std::string eng = ExtractQueryParam(query_str, "engine");
    auto res = CheckAnchorCompatibility(LoadBuiltinAnchors("tools/capture/samples"), aid, eng);
    std::ostringstream out;
    out << "{\"compatible\":" << (res.compatible ? "true" : "false")
        << ",\"anchor_found\":" << (res.anchor_found ? "true" : "false")
        << ",\"anchor_id\":\"" << JsonEscape(res.anchor_id)
        << "\",\"engine_flavor\":\"" << JsonEscape(res.engine_flavor)
        << "\",\"os_family\":\"" << JsonEscape(res.os_family)
        << "\",\"notes\":\"" << JsonEscape(res.notes) << "\"}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "GET" && path == "/api/v1/audit-logs/search") {
    std::string ev = ExtractQueryParam(query_str, "event");
    auto entries = FilterAuditByEvent(ledger_, ev, 100);
    std::ostringstream out;
    out << "{\"count\":" << entries.size() << ",\"entries\":[";
    for (std::size_t i = 0; i < entries.size(); ++i) {
      if (i > 0) out << ",";
      out << "{\"seq\":" << entries[i].seq
          << ",\"timestamp_utc\":\"" << JsonEscape(entries[i].timestamp_utc)
          << "\",\"event\":\"" << JsonEscape(entries[i].event)
          << "\",\"detail\":\"" << JsonEscape(entries[i].detail)
          << "\",\"hash\":\"" << JsonEscape(entries[i].hash) << "\"}";
    }
    out << "]}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "GET" && path == "/api/v1/profiles/batch-status") {
    auto rows = BuildBatchStatus(store_, launcher_, relays_, meta_store_);
    std::ostringstream out;
    out << "{\"count\":" << rows.size() << ",\"profiles\":[";
    for (std::size_t i = 0; i < rows.size(); ++i) {
      if (i > 0) out << ",";
      out << "{\"profile_id\":\"" << JsonEscape(rows[i].profile_id)
          << "\",\"name\":\"" << JsonEscape(rows[i].name)
          << "\",\"anchor_id\":\"" << JsonEscape(rows[i].anchor_id)
          << "\",\"engine_flavor\":\"" << JsonEscape(rows[i].engine_flavor)
          << "\",\"running\":" << (rows[i].running ? "true" : "false")
          << ",\"relay_active\":" << (rows[i].relay_active ? "true" : "false")
          << ",\"group_name\":\"" << JsonEscape(rows[i].group_name) << "\"}";
    }
    out << "]}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "GET" && path == "/api/v1/captures/summary") {
    auto sum = SummarizeCaptures(captures_);
    std::ostringstream out;
    out << "{\"total_captures\":" << sum.total_captures
        << ",\"unique_gpu_renderers\":" << sum.unique_gpu_renderers
        << ",\"by_os_family\":{";
    bool first = true;
    for (const auto& kv : sum.by_os_family) {
      if (!first) out << ",";
      first = false;
      out << "\"" << JsonEscape(kv.first) << "\":" << kv.second;
    }
    out << "}}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "GET" && path == "/api/v1/profiles/by-tag") {
    std::string tag = ExtractQueryParam(query_str, "tag");
    auto list = FilterProfilesByTag(store_, meta_store_, tag);
    std::ostringstream out;
    out << "{\"count\":" << list.size() << ",\"profiles\":[";
    for (std::size_t i = 0; i < list.size(); ++i) {
      if (i > 0) out << ",";
      out << "{\"id\":\"" << JsonEscape(list[i].id)
          << "\",\"name\":\"" << JsonEscape(list[i].name)
          << "\",\"anchor_id\":\"" << JsonEscape(list[i].anchor_id)
          << "\",\"engine_flavor\":\"" << JsonEscape(list[i].engine_flavor) << "\"}";
    }
    out << "]}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "GET" && path == "/api/v1/profiles/by-group") {
    std::string group = ExtractQueryParam(query_str, "group");
    auto list = FilterProfilesByGroup(store_, meta_store_, group);
    std::ostringstream out;
    out << "{\"count\":" << list.size() << ",\"profiles\":[";
    for (std::size_t i = 0; i < list.size(); ++i) {
      if (i > 0) out << ",";
      out << "{\"id\":\"" << JsonEscape(list[i].id)
          << "\",\"name\":\"" << JsonEscape(list[i].name)
          << "\",\"anchor_id\":\"" << JsonEscape(list[i].anchor_id)
          << "\",\"engine_flavor\":\"" << JsonEscape(list[i].engine_flavor) << "\"}";
    }
    out << "]}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "GET" && path == "/api/v1/profiles/drift") {
    auto report = AnalyzeProfileDrift(store_.ListProfiles(), LoadBuiltinAnchors("tools/capture/samples"));
    SendHttpJson(fd, 200, "OK", ProfileDriftReportToJson(report));
    return;
  }
  if (method == "GET" && path == "/api/v1/profiles/diff") {
    std::string id_a = ExtractQueryParam(query_str, "a");
    std::string id_b = ExtractQueryParam(query_str, "b");
    if (id_a.empty() || id_b.empty()) {
      SendHttpJson(fd, 400, "Bad Request", "{\"error\":\"Missing query parameters a and b\"}");
    } else {
      auto prof_a = store_.GetProfile(id_a);
      auto prof_b = store_.GetProfile(id_b);
      if (!prof_a || !prof_b) {
        SendHttpJson(fd, 404, "Not Found", "{\"error\":\"One or both profiles not found\"}");
      } else {
        auto d = CompareProfiles(*prof_a, *prof_b);
        std::ostringstream out;
        out << "{\"profile_a_id\":\"" << JsonEscape(d.profile_a_id)
            << "\",\"profile_b_id\":\"" << JsonEscape(d.profile_b_id)
            << "\",\"identical\":" << (d.identical ? "true" : "false")
            << ",\"changed_fields\":[";
        for (std::size_t i = 0; i < d.changed_fields.size(); ++i) {
          if (i > 0) out << ",";
          out << "\"" << JsonEscape(d.changed_fields[i]) << "\"";
        }
        out << "]}";
        SendHttpJson(fd, 200, "OK", out.str());
      }
    }
    return;
  }
  if (method == "GET" && path == "/api/v1/engines/summary") {
    auto sum = SummarizeEngines(store_);
    std::ostringstream out;
    out << "{\"total_registered\":" << sum.total_registered
        << ",\"valid_count\":" << sum.valid_count
        << ",\"invalid_count\":" << sum.invalid_count
        << ",\"by_engine\":{";
    bool first = true;
    for (const auto& kv : sum.by_engine) {
      if (!first) out << ",";
      first = false;
      out << "\"" << JsonEscape(kv.first) << "\":" << kv.second;
    }
    out << "}}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "GET" && path == "/api/v1/profiles/collision-audit") {
    auto rep = AuditProfileCollisions(store_);
    std::ostringstream out;
    out << "{\"total_profiles\":" << rep.total_profiles
        << ",\"duplicate_names\":" << rep.duplicate_names
        << ",\"duplicate_anchors\":" << rep.duplicate_anchors
        << ",\"uniqueness_score\":" << rep.uniqueness_score
        << ",\"findings\":[";
    for (std::size_t i = 0; i < rep.findings.size(); ++i) {
      if (i > 0) out << ",";
      out << "\"" << JsonEscape(rep.findings[i]) << "\"";
    }
    out << "]}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "POST" && path.rfind("/api/v1/profiles/", 0) == 0 &&
             path.size() > std::strlen("/api/v1/profiles/") + 13 &&
             path.substr(path.size() - 13) == "/policy-check") {
    std::string pid = path.substr(std::strlen("/api/v1/profiles/"),
                                  path.size() - std::strlen("/api/v1/profiles/") - 13);
    auto prof = store_.GetProfile(pid);
    if (!prof) {
      SendHttpJson(fd, 404, "Not Found", "{\"error\":\"Profile not found\"}");
    } else {
      auto pol = EvaluateLaunchPolicy(*prof, store_, relays_);
      std::ostringstream out;
      out << "{\"launch_allowed\":" << (pol.launch_allowed ? "true" : "false")
          << ",\"verified_engine_present\":" << (pol.verified_engine_present ? "true" : "false")
          << ",\"proxy_relay_active\":" << (pol.proxy_relay_active ? "true" : "false")
          << ",\"blockers\":[";
      for (std::size_t i = 0; i < pol.blockers.size(); ++i) {
        if (i > 0) out << ",";
        out << "\"" << JsonEscape(pol.blockers[i]) << "\"";
      }
      out << "],\"warnings\":[";
      for (std::size_t i = 0; i < pol.warnings.size(); ++i) {
        if (i > 0) out << ",";
        out << "\"" << JsonEscape(pol.warnings[i]) << "\"";
      }
      out << "]}";
      SendHttpJson(fd, 200, "OK", out.str());
    }
    return;
  }
  if (method == "GET" && path == "/api/v1/profiles") {
    auto list = FilterProfiles(store_.ListProfiles(), ExtractQueryParam(query_str, "search"), ExtractQueryParam(query_str, "engine"));
    std::ostringstream out;
    out << "{\"count\":" << list.size() << ",\"profiles\":[";
    for (std::size_t i = 0; i < list.size(); ++i) {
      if (i > 0) out << ",";
      out << "{\"id\":\"" << JsonEscape(list[i].id)
          << "\",\"name\":\"" << JsonEscape(list[i].name)
          << "\",\"anchor_id\":\"" << JsonEscape(list[i].anchor_id)
          << "\",\"engine_flavor\":\"" << JsonEscape(list[i].engine_flavor)
          << "\",\"created_at\":\"" << JsonEscape(list[i].created_at) << "\"}";
    }
    out << "]}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "POST" && path == "/api/v1/profiles/export-encrypted") {
    std::string pw = ExtractJsonString(body, "passphrase");
    auto res = ExportEncryptedProfiles(store_, pw);
    if (!res.ok) {
      SendHttpJson(fd, 400, "Bad Request", "{\"error\":\"" + JsonEscape(res.error) + "\"}");
    } else {
      std::ostringstream out;
      out << "{\"alg\":\"AES-256-GCM\",\"kdf\":\"PBKDF2-HMAC-SHA256\",\"iterations\":200000,"
          << "\"profile_count\":" << res.profile_count << ","
          << "\"salt_hex\":\"" << res.envelope.salt_hex << "\","
          << "\"iv_hex\":\"" << res.envelope.iv_hex << "\","
          << "\"tag_hex\":\"" << res.envelope.tag_hex << "\","
          << "\"ciphertext_hex\":\"" << res.envelope.ciphertext_hex << "\"}";
      SendHttpJson(fd, 200, "OK", out.str());
    }
    return;
  }
  if (method == "POST" && path == "/api/v1/profiles/import-encrypted") {
    EncryptedEnvelope env;
    env.salt_hex = ExtractJsonString(body, "salt_hex");
    env.iv_hex = ExtractJsonString(body, "iv_hex");
    env.tag_hex = ExtractJsonString(body, "tag_hex");
    env.ciphertext_hex = ExtractJsonString(body, "ciphertext_hex");
    std::string pw = ExtractJsonString(body, "passphrase");
    auto res = ImportEncryptedProfiles(store_, env, pw);
    if (!res.ok) {
      SendHttpJson(fd, 401, "Unauthorized", "{\"error\":\"" + JsonEscape(res.error) + "\"}");
    } else {
      std::ostringstream out;
      out << "{\"imported\":true,\"imported_count\":" << res.imported_count << "}";
      SendHttpJson(fd, 200, "OK", out.str());
    }
    return;
  }
  if (method == "POST" && path == "/api/v1/profiles") {
    std::string name = ExtractJsonString(body, "name");
    std::string anchor = ExtractJsonString(body, "anchor_id");
    std::string flavor = ExtractJsonString(body, "engine_flavor");
    auto rec = store_.CreateProfile(name, anchor, flavor);
    ledger_.Append("profile.create", rec.id + ":" + rec.name);
    std::ostringstream out;
    out << "{\"id\":\"" << JsonEscape(rec.id)
        << "\",\"name\":\"" << JsonEscape(rec.name)
        << "\",\"anchor_id\":\"" << JsonEscape(rec.anchor_id)
        << "\",\"engine_flavor\":\"" << JsonEscape(rec.engine_flavor)
        << "\",\"created_at\":\"" << JsonEscape(rec.created_at) << "\"}";
    SendHttpJson(fd, 201, "Created", out.str());
    return;
  }
  if (method == "POST" && path.rfind("/api/v1/profiles/", 0) == 0 &&
             path.size() > std::strlen("/api/v1/profiles/") + 10 &&
             path.substr(path.size() - 10) == "/snapshots") {
    std::string pid = path.substr(std::strlen("/api/v1/profiles/"),
                                  path.size() - std::strlen("/api/v1/profiles/") - 10);
    auto prof = store_.GetProfile(pid);
    if (!prof) {
      SendHttpJson(fd, 404, "Not Found", "{\"error\":\"Profile not found\"}");
    } else {
      std::string label = ExtractJsonString(body, "label");
      auto snap = snapshots_.CreateSnapshot(*prof, label);
      if (!snap) {
        SendHttpJson(fd, 500, "Internal Server Error", "{\"error\":\"Failed to create snapshot\"}");
      } else {
        ledger_.Append("profile.snapshot", pid + ":" + snap->snapshot_id);
        std::ostringstream out;
        out << "{\"snapshot_id\":\"" << JsonEscape(snap->snapshot_id)
            << "\",\"profile_id\":\"" << JsonEscape(snap->profile_id)
            << "\",\"label\":\"" << JsonEscape(snap->label)
            << "\",\"sha256\":\"" << JsonEscape(snap->sha256)
            << "\",\"verified\":" << (snapshots_.VerifySnapshot(pid, snap->snapshot_id) ? "true" : "false") << "}";
        SendHttpJson(fd, 201, "Created", out.str());
      }
    }
    return;
  }
  if (method == "GET" && path.rfind("/api/v1/profiles/", 0) == 0 &&
             path.size() > std::strlen("/api/v1/profiles/") + 10 &&
             path.substr(path.size() - 10) == "/snapshots") {
    std::string pid = path.substr(std::strlen("/api/v1/profiles/"),
                                  path.size() - std::strlen("/api/v1/profiles/") - 10);
    auto snaps = snapshots_.ListSnapshots(pid);
    std::ostringstream out;
    out << "{\"count\":" << snaps.size() << ",\"snapshots\":[";
    for (std::size_t i = 0; i < snaps.size(); ++i) {
      if (i > 0) out << ",";
      out << "{\"snapshot_id\":\"" << JsonEscape(snaps[i].snapshot_id)
          << "\",\"label\":\"" << JsonEscape(snaps[i].label)
          << "\",\"sha256\":\"" << JsonEscape(snaps[i].sha256)
          << "\",\"verified\":" << (snapshots_.VerifySnapshot(pid, snaps[i].snapshot_id) ? "true" : "false") << "}";
    }
    out << "]}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "GET" && path.rfind("/api/v1/profiles/", 0) == 0 &&
             path.find("/snapshots/") != std::string::npos) {
    auto pos = path.find("/snapshots/");
    std::string pid = path.substr(std::strlen("/api/v1/profiles/"),
                                  pos - std::strlen("/api/v1/profiles/"));
    std::string sid = path.substr(pos + std::strlen("/snapshots/"));
    auto found = FindSnapshotById(snapshots_, pid, sid);
    if (!found) {
      SendHttpJson(fd, 404, "Not Found", "{\"error\":\"Snapshot not found\"}");
    } else {
      std::ostringstream out;
      out << "{\"snapshot_id\":\"" << JsonEscape(found->snapshot_id)
          << "\",\"profile_id\":\"" << JsonEscape(found->profile_id)
          << "\",\"label\":\"" << JsonEscape(found->label)
          << "\",\"sha256\":\"" << JsonEscape(found->sha256)
          << "\",\"verified\":" << (snapshots_.VerifySnapshot(pid, found->snapshot_id) ? "true" : "false") << "}";
      SendHttpJson(fd, 200, "OK", out.str());
    }
    return;
  }
  if (method == "POST" && path.rfind("/api/v1/profiles/", 0) == 0 &&
             path.size() > std::strlen("/api/v1/profiles/") + 7 &&
             path.substr(path.size() - 7) == "/launch") {
    std::string pid = path.substr(std::strlen("/api/v1/profiles/"),
                                  path.size() - std::strlen("/api/v1/profiles/") - 7);
    auto prof = store_.GetProfile(pid);
    if (!prof) {
      SendHttpJson(fd, 404, "Not Found", "{\"error\":\"Profile not found\"}");
    } else {
      std::string bin = ExtractJsonString(body, "binary_path");
      std::string cap_id = ExtractJsonString(body, "capture_id");
      uint16_t proxy_port = 0;
      if (auto relay = relays_.GetRelay(pid)) {
        proxy_port = relay->local_port;
      }
      auto res = launcher_.LaunchProfile(*prof, store_, bin, proxy_port, cap_id);
      if (!res.ok) {
        SendHttpJson(fd, 409, "Conflict", "{\"error\":\"" + JsonEscape(res.error) + "\"}");
      } else {
        std::ostringstream out;
        out << "{\"launched\":true,\"profile_id\":\"" << JsonEscape(res.info.profile_id)
            << "\",\"pid\":" << res.info.pid
            << ",\"profile_config_path\":\"" << JsonEscape(res.info.profile_config_path)
            << "\",\"user_data_dir\":\"" << JsonEscape(res.info.user_data_dir)
            << "\",\"proxy_port\":" << res.info.proxy_port << "}";
        SendHttpJson(fd, 200, "OK", out.str());
      }
    }
    return;
  }
  if (method == "POST" && path.rfind("/api/v1/profiles/", 0) == 0 &&
             path.size() > std::strlen("/api/v1/profiles/") + 5 &&
             path.substr(path.size() - 5) == "/stop") {
    std::string pid = path.substr(std::strlen("/api/v1/profiles/"),
                                  path.size() - std::strlen("/api/v1/profiles/") - 5);
    bool stopped = launcher_.StopProfile(pid);
    if (!stopped) {
      SendHttpJson(fd, 404, "Not Found", "{\"error\":\"Profile process not running\"}");
    } else {
      SendHttpJson(fd, 200, "OK", "{\"stopped\":true,\"profile_id\":\"" + JsonEscape(pid) + "\"}");
    }
    return;
  }
  if (method == "DELETE" && path.rfind("/api/v1/profiles/", 0) == 0) {
    std::string pid = path.substr(std::strlen("/api/v1/profiles/"));
    launcher_.StopProfile(pid);
    relays_.StopRelay(pid);
    if (store_.DeleteProfile(pid)) {
      SendHttpJson(fd, 200, "OK", "{\"deleted\":true,\"id\":\"" + JsonEscape(pid) + "\"}");
    } else {
      SendHttpJson(fd, 404, "Not Found", "{\"error\":\"Profile not found\"}");
    }
    return;
  }
  if (method == "GET" && path == "/api/v1/processes") {
    auto procs = launcher_.ListRunning();
    std::ostringstream out;
    out << "{\"count\":" << procs.size() << ",\"processes\":[";
    for (std::size_t i = 0; i < procs.size(); ++i) {
      if (i > 0) out << ",";
      out << "{\"profile_id\":\"" << JsonEscape(procs[i].profile_id)
          << "\",\"pid\":" << procs[i].pid
          << ",\"proxy_port\":" << procs[i].proxy_port << "}";
    }
    out << "]}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "POST" && path == "/api/v1/proxies/bulk-parse") {
    std::string raw_txt = ExtractJsonString(body, "raw");
    auto res = ParseBulkProxyList(raw_txt);
    std::ostringstream out;
    out << "{\"count\":" << res.entries.size()
        << ",\"skipped_lines\":" << res.skipped_lines
        << ",\"entries\":[";
    for (std::size_t i = 0; i < res.entries.size(); ++i) {
      if (i > 0) out << ",";
      out << "{\"scheme\":\"" << JsonEscape(res.entries[i].scheme)
          << "\",\"host\":\"" << JsonEscape(res.entries[i].host)
          << "\",\"port\":" << res.entries[i].port
          << ",\"authenticated\":" << (res.entries[i].username.empty() ? "false" : "true") << "}";
    }
    out << "]}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "GET" && path == "/api/v1/engines/verify-all") {
    auto sum = VerifyAllRegisteredEngines(store_);
    std::ostringstream out;
    out << "{\"total\":" << sum.total
        << ",\"valid\":" << sum.valid
        << ",\"tampered\":" << sum.tampered
        << ",\"tampered_ids\":[";
    for (std::size_t i = 0; i < sum.tampered_ids.size(); ++i) {
      if (i > 0) out << ",";
      out << "\"" << JsonEscape(sum.tampered_ids[i]) << "\"";
    }
    out << "]}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "POST" && path == "/api/v1/proxies/probe") {
    std::string phost = ExtractJsonString(body, "host");
    uint16_t pport = ExtractJsonUint16(body, "port");
    auto res = ProbeTcpEndpoint(phost, pport, 2000);
    std::ostringstream out;
    out << "{\"reachable\":" << (res.reachable ? "true" : "false")
        << ",\"latency_ms\":" << res.latency_ms
        << ",\"error\":\"" << JsonEscape(res.error) << "\"}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "POST" && path == "/api/v1/proxies/start") {
    ProxyRelayConfig cfg;
    cfg.profile_id = ExtractJsonString(body, "profile_id");
    cfg.upstream_scheme = ToLower(ExtractJsonString(body, "upstream_scheme"));
    cfg.upstream_host = ExtractJsonString(body, "upstream_host");
    cfg.upstream_port = ExtractJsonUint16(body, "upstream_port");
    cfg.username = ExtractJsonString(body, "username");
    cfg.password = ExtractJsonString(body, "password");
    auto info = relays_.StartRelay(cfg);
    if (!info) {
      SendHttpJson(fd, 400, "Bad Request", "{\"error\":\"Invalid proxy relay configuration\"}");
    } else {
      std::ostringstream out;
      out << "{\"profile_id\":\"" << JsonEscape(info->profile_id)
          << "\",\"local_host\":\"" << JsonEscape(info->local_host)
          << "\",\"local_port\":" << info->local_port
          << ",\"upstream_scheme\":\"" << JsonEscape(info->upstream_scheme)
          << "\",\"authenticated\":" << (info->authenticated ? "true" : "false") << "}";
      SendHttpJson(fd, 201, "Created", out.str());
    }
    return;
  }
  if (method == "POST" && path == "/api/v1/proxies/stop") {
    std::string pid = ExtractJsonString(body, "profile_id");
    if (relays_.StopRelay(pid)) {
      SendHttpJson(fd, 200, "OK", "{\"stopped\":true,\"profile_id\":\"" + JsonEscape(pid) + "\"}");
    } else {
      SendHttpJson(fd, 404, "Not Found", "{\"error\":\"Proxy relay not found\"}");
    }
    return;
  }
  if (method == "GET" && path == "/api/v1/proxies/health") {
    auto rep = EvaluateRelayHealth(relays_.ListRelays(), store_.ListProfiles());
    SendHttpJson(fd, 200, "OK", RelayHealthToJson(rep));
    return;
  }
  if (method == "GET" && path == "/api/v1/proxies/rotation-plan") {
    std::size_t threshold = 2;
    std::string th_str = ExtractQueryParam(query_str, "threshold");
    if (!th_str.empty()) {
      try {
        long long v = std::stoll(th_str);
        if (v >= 1 && v <= 10000) threshold = static_cast<std::size_t>(v);
      } catch (...) {
      }
    }
    auto plan = BuildProxyRotationPlan(store_.ListProfiles(), relays_.ListRelays(), threshold);
    SendHttpJson(fd, 200, "OK", ProxyRotationPlanToJson(plan));
    return;
  }
  if (method == "GET" && path == "/api/v1/proxies/summary") {
    auto sum = SummarizeRelays(relays_);
    std::ostringstream out;
    out << "{\"total_active\":" << sum.total_active
        << ",\"http_count\":" << sum.http_count
        << ",\"socks5_count\":" << sum.socks5_count
        << ",\"profile_ids\":[";
    for (std::size_t i = 0; i < sum.profile_ids.size(); ++i) {
      if (i > 0) out << ",";
      out << "\"" << JsonEscape(sum.profile_ids[i]) << "\"";
    }
    out << "]}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "GET" && path == "/api/v1/proxies") {
    auto list = relays_.ListRelays();
    std::ostringstream out;
    out << "{\"count\":" << list.size() << ",\"relays\":[";
    for (std::size_t i = 0; i < list.size(); ++i) {
      if (i > 0) out << ",";
      out << "{\"profile_id\":\"" << JsonEscape(list[i].profile_id)
          << "\",\"local_host\":\"" << JsonEscape(list[i].local_host)
          << "\",\"local_port\":" << list[i].local_port
          << ",\"upstream_scheme\":\"" << JsonEscape(list[i].upstream_scheme)
          << "\",\"authenticated\":" << (list[i].authenticated ? "true" : "false") << "}";
    }
    out << "]}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "POST" && path == "/api/v1/captures/import") {
    std::string cid = ExtractJsonString(body, "capture_id");
    std::string osf = ExtractJsonString(body, "os_family");
    std::string gpu = ExtractJsonString(body, "gpu_renderer");
    std::string ua = ExtractJsonString(body, "user_agent");
    std::string tz = ExtractJsonString(body, "timezone");
    std::string loc = ExtractJsonString(body, "locale");
    auto res = captures_.ImportCapture(cid, osf, gpu, ua, tz, loc, body);
    if (!res.ok) {
      SendHttpJson(fd, 422, "Unprocessable Entity", "{\"error\":\"" + JsonEscape(res.error) + "\"}");
    } else {
      std::ostringstream out;
      out << "{\"imported\":true,\"capture_id\":\"" << JsonEscape(res.record.capture_id)
          << "\",\"os_family\":\"" << JsonEscape(res.record.os_family)
          << "\",\"sha256\":\"" << JsonEscape(res.record.sha256) << "\"}";
      SendHttpJson(fd, 201, "Created", out.str());
    }
    return;
  }
  if (method == "GET" && path == "/api/v1/captures") {
    std::string os_filter = ExtractQueryParam(query_str, "os");
    auto list = os_filter.empty() ? captures_.ListCaptures()
                                  : FilterCapturesByOs(captures_, os_filter);
    std::ostringstream out;
    out << "{\"count\":" << list.size() << ",\"captures\":[";
    for (std::size_t i = 0; i < list.size(); ++i) {
      if (i > 0) out << ",";
      out << "{\"capture_id\":\"" << JsonEscape(list[i].capture_id)
          << "\",\"os_family\":\"" << JsonEscape(list[i].os_family)
          << "\",\"gpu_renderer\":\"" << JsonEscape(list[i].gpu_renderer)
          << "\",\"sha256\":\"" << JsonEscape(list[i].sha256) << "\"}";
    }
    out << "]}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "GET" && path.rfind("/api/v1/captures/", 0) == 0) {
    std::string cid = path.substr(std::strlen("/api/v1/captures/"));
    auto found = FindCaptureById(captures_, cid);
    if (!found) {
      SendHttpJson(fd, 404, "Not Found", "{\"error\":\"Capture not found\"}");
    } else {
      std::ostringstream out;
      out << "{\"capture_id\":\"" << JsonEscape(found->capture_id)
          << "\",\"os_family\":\"" << JsonEscape(found->os_family)
          << "\",\"gpu_renderer\":\"" << JsonEscape(found->gpu_renderer)
          << "\",\"user_agent\":\"" << JsonEscape(found->user_agent)
          << "\",\"timezone\":\"" << JsonEscape(found->timezone)
          << "\",\"locale\":\"" << JsonEscape(found->locale)
          << "\",\"sha256\":\"" << JsonEscape(found->sha256) << "\"}";
      SendHttpJson(fd, 200, "OK", out.str());
    }
    return;
  }
  if (method == "POST" && path == "/api/v1/engines/register") {
    std::string eng = ExtractJsonString(body, "engine");
    std::string ver = ExtractJsonString(body, "version");
    std::string bin = ExtractJsonString(body, "binary_path");
    if (eng.empty() || ver.empty() || bin.empty()) {
      SendHttpJson(fd, 400, "Bad Request",
                   "{\"error\":\"Missing engine, version, or binary_path\"}");
    } else if (!store_.RegisterEngine(eng, ver, bin, prism_engine_module_count())) {
      SendHttpJson(fd, 422, "Unprocessable Entity",
                   "{\"error\":\"Engine binary not readable for SHA-256 registration\"}");
    } else {
      bool valid = store_.VerifyEngineIntegrity(eng, ver);
      ledger_.Append("engine.register", eng + ":" + ver);
      std::ostringstream out;
      out << "{\"registered\":true,\"engine\":\"" << JsonEscape(eng)
          << "\",\"version\":\"" << JsonEscape(ver)
          << "\",\"integrity_valid\":" << (valid ? "true" : "false") << "}";
      SendHttpJson(fd, 201, "Created", out.str());
    }
    return;
  }
  if (method == "GET" && path == "/api/v1/engines/status") {
    auto engs = store_.ListEngines();
    std::ostringstream out;
    out << "{\"stock_chrome_faking\":false,\"installed_count\":" << engs.size() << ",\"engines\":[";
    for (std::size_t i = 0; i < engs.size(); ++i) {
      if (i > 0) out << ",";
      bool valid = store_.VerifyEngineIntegrity(engs[i].engine, engs[i].version);
      out << "{\"engine\":\"" << JsonEscape(engs[i].engine)
          << "\",\"version\":\"" << JsonEscape(engs[i].version)
          << "\",\"sha256\":\"" << JsonEscape(engs[i].sha256)
          << "\",\"cpp_modules\":" << engs[i].cpp_modules
          << ",\"integrity_valid\":" << (valid ? "true" : "false") << "}";
    }
    out << "]}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "POST" && path.rfind("/api/v1/profiles/", 0) == 0 &&
             path.size() > std::strlen("/api/v1/profiles/") + 6 &&
             path.substr(path.size() - 6) == "/clone") {
    std::string pid = path.substr(std::strlen("/api/v1/profiles/"),
                                  path.size() - std::strlen("/api/v1/profiles/") - 6);
    std::string new_name = ExtractJsonString(body, "name");
    auto cloned = CloneProfileRecord(store_, pid, new_name);
    if (!cloned) {
      SendHttpJson(fd, 404, "Not Found", "{\"error\":\"Source profile not found\"}");
    } else {
      ledger_.Append("profile.clone", pid + "->" + cloned->id);
      std::ostringstream out;
      out << "{\"id\":\"" << JsonEscape(cloned->id)
          << "\",\"name\":\"" << JsonEscape(cloned->name)
          << "\",\"anchor_id\":\"" << JsonEscape(cloned->anchor_id)
          << "\",\"engine_flavor\":\"" << JsonEscape(cloned->engine_flavor)
          << "\",\"created_at\":\"" << JsonEscape(cloned->created_at) << "\"}";
      SendHttpJson(fd, 201, "Created", out.str());
    }
    return;
  }
  if (method == "GET" && path == "/api/v1/anchors") {
    auto anchors = FilterAnchorsByOs(LoadBuiltinAnchors("tools/capture/samples"), ExtractQueryParam(query_str, "os"));
    std::ostringstream out;
    out << "{\"count\":" << anchors.size() << ",\"anchors\":[";
    for (std::size_t i = 0; i < anchors.size(); ++i) {
      if (i > 0) out << ",";
      out << "{\"anchor_id\":\"" << JsonEscape(anchors[i].anchor_id)
          << "\",\"os_family\":\"" << JsonEscape(anchors[i].os_family)
          << "\",\"gpu_renderer\":\"" << JsonEscape(anchors[i].gpu_renderer)
          << "\",\"timezone\":\"" << JsonEscape(anchors[i].timezone) << "\"}";
    }
    out << "]}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "GET" && path.rfind("/api/v1/anchors/", 0) == 0) {
    std::string aid = path.substr(std::strlen("/api/v1/anchors/"));
    auto found = FindAnchorById(LoadBuiltinAnchors("tools/capture/samples"), aid);
    if (!found) {
      SendHttpJson(fd, 404, "Not Found", "{\"error\":\"Anchor not found\"}");
    } else {
      std::ostringstream out;
      out << "{\"anchor_id\":\"" << JsonEscape(found->anchor_id)
          << "\",\"os_family\":\"" << JsonEscape(found->os_family)
          << "\",\"gpu_renderer\":\"" << JsonEscape(found->gpu_renderer)
          << "\",\"timezone\":\"" << JsonEscape(found->timezone) << "\"}";
      SendHttpJson(fd, 200, "OK", out.str());
    }
    return;
  }
  if (method == "GET" && path == "/api/v1/fleet/summary") {
    auto sum = SummarizeFleet(store_, snapshots_, relays_, launcher_);
    std::ostringstream out;
    out << "{\"total_profiles\":" << sum.total_profiles
        << ",\"running_profiles\":" << sum.running_profiles
        << ",\"active_relays\":" << sum.active_relays
        << ",\"total_snapshots\":" << sum.total_snapshots
        << ",\"by_engine_flavor\":{";
    bool first = true;
    for (const auto& kv : sum.by_engine_flavor) {
      if (!first) out << ",";
      first = false;
      out << "\"" << JsonEscape(kv.first) << "\":" << kv.second;
    }
    out << "},\"by_anchor_id\":{";
    first = true;
    for (const auto& kv : sum.by_anchor_id) {
      if (!first) out << ",";
      first = false;
      out << "\"" << JsonEscape(kv.first) << "\":" << kv.second;
    }
    out << "}}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "GET" && path.rfind("/api/v1/profiles/", 0) == 0 &&
             path.size() > std::strlen("/api/v1/profiles/") + std::strlen("/activity") &&
             path.substr(path.size() - std::strlen("/activity")) == "/activity") {
    std::string pid = path.substr(
        std::strlen("/api/v1/profiles/"),
        path.size() - std::strlen("/api/v1/profiles/") - std::strlen("/activity"));
    auto prof = store_.GetProfile(pid);
    if (!prof) {
      SendHttpJson(fd, 404, "Not Found", "{\"error\":\"Profile not found\"}");
    } else {
      std::size_t lim = 50;
      std::string l_str = ExtractQueryParam(query_str, "limit");
      if (!l_str.empty()) {
        try {
          long long v = std::stoll(l_str);
          if (v >= 0 && v <= 10000) lim = static_cast<std::size_t>(v);
        } catch (...) {
        }
      }
      auto rep = BuildProfileActivityReport(*prof, ledger_, lim);
      SendHttpJson(fd, 200, "OK", ProfileActivityToJson(rep));
    }
    return;
  }
  if (method == "GET" && path.rfind("/api/v1/profiles/", 0) == 0 &&
             path.size() > std::strlen("/api/v1/profiles/") + std::strlen("/health-score") &&
             path.substr(path.size() - std::strlen("/health-score")) == "/health-score") {
    std::string pid = path.substr(
        std::strlen("/api/v1/profiles/"),
        path.size() - std::strlen("/api/v1/profiles/") - std::strlen("/health-score"));
    auto prof = store_.GetProfile(pid);
    if (!prof) {
      SendHttpJson(fd, 404, "Not Found", "{\"error\":\"Profile not found\"}");
    } else {
      bool eng_reg = false;
      for (const auto& eng : store_.ListEngines()) {
        if (eng.engine == prof->engine_flavor) {
          eng_reg = true;
          break;
        }
      }
      auto rep = ComputeProfileHealthScore(*prof,
                                           LoadBuiltinAnchors("tools/capture/samples"),
                                           relays_.ListRelays(),
                                           snapshots_.ListSnapshots(pid),
                                           eng_reg);
      SendHttpJson(fd, 200, "OK", ProfileHealthScoreToJson(rep));
    }
    return;
  }
  if (method == "GET" && path.rfind("/api/v1/profiles/", 0) == 0 &&
             path.size() > std::strlen("/api/v1/profiles/") + std::strlen("/export-plan") &&
             path.substr(path.size() - std::strlen("/export-plan")) == "/export-plan") {
    std::string pid = path.substr(
        std::strlen("/api/v1/profiles/"),
        path.size() - std::strlen("/api/v1/profiles/") - std::strlen("/export-plan"));
    auto prof = store_.GetProfile(pid);
    if (!prof) {
      SendHttpJson(fd, 404, "Not Found", "{\"error\":\"Profile not found\"}");
    } else {
      bool inc_snaps = true;
      std::string inc_str = ExtractQueryParam(query_str, "include_snapshots");
      if (inc_str == "false" || inc_str == "0") inc_snaps = false;
      std::vector<std::string> tags;
      if (auto meta = meta_store_.GetMeta(pid); meta && !meta->tags_csv.empty()) {
        std::istringstream iss(meta->tags_csv);
        std::string tok;
        while (std::getline(iss, tok, ',')) {
          if (!tok.empty()) tags.push_back(tok);
        }
      }
      bool has_relay = false;
      for (const auto& r : relays_.ListRelays()) {
        if (r.profile_id == pid) {
          has_relay = true;
          break;
        }
      }
      auto plan = BuildProfileExportPlan(*prof, snapshots_.ListSnapshots(pid),
                                         tags, has_relay, inc_snaps);
      SendHttpJson(fd, 200, "OK", ProfileExportPlanToJson(plan));
    }
    return;
  }
  if (method == "GET" && path.rfind("/api/v1/profiles/", 0) == 0 &&
             path.size() > std::strlen("/api/v1/profiles/") + std::strlen("/clone-plan") &&
             path.substr(path.size() - std::strlen("/clone-plan")) == "/clone-plan") {
    std::string pid = path.substr(
        std::strlen("/api/v1/profiles/"),
        path.size() - std::strlen("/api/v1/profiles/") - std::strlen("/clone-plan"));
    auto prof = store_.GetProfile(pid);
    if (!prof) {
      SendHttpJson(fd, 404, "Not Found", "{\"error\":\"Profile not found\"}");
    } else {
      std::size_t cnt = 3;
      std::string c_str = ExtractQueryParam(query_str, "count");
      if (!c_str.empty()) {
        try {
          long long v = std::stoll(c_str);
          if (v >= 0 && v <= 1000) cnt = static_cast<std::size_t>(v);
        } catch (...) {
        }
      }
      auto plan = BuildProfileClonePlan(*prof, store_.ListProfiles(),
                                        LoadBuiltinAnchors("tools/capture/samples"), cnt);
      SendHttpJson(fd, 200, "OK", ProfileClonePlanToJson(plan));
    }
    return;
  }
  if (method == "GET" && path.rfind("/api/v1/profiles/", 0) == 0 &&
             path.size() > std::strlen("/api/v1/profiles/") + 10 &&
             path.substr(path.size() - 10) == "/preflight") {
    std::string pid = path.substr(std::strlen("/api/v1/profiles/"),
                                  path.size() - std::strlen("/api/v1/profiles/") - 10);
    auto prof = store_.GetProfile(pid);
    if (!prof) {
      SendHttpJson(fd, 404, "Not Found", "{\"error\":\"Profile not found\"}");
    } else {
      bool eng_reg = false;
      for (const auto& eng : store_.ListEngines()) {
        if (eng.engine == prof->engine_flavor) {
          eng_reg = true;
          break;
        }
      }
      auto rep = RunLaunchPreflight(*prof,
                                    LoadBuiltinAnchors("tools/capture/samples"),
                                    relays_.ListRelays(),
                                    eng_reg);
      SendHttpJson(fd, 200, "OK", LaunchPreflightToJson(rep));
    }
    return;
  }
  if (method == "GET" && path.rfind("/api/v1/profiles/", 0) == 0 &&
             path.size() > std::strlen("/api/v1/profiles/") + 9 &&
             path.substr(path.size() - 9) == "/validate") {
    std::string pid = path.substr(std::strlen("/api/v1/profiles/"),
                                  path.size() - std::strlen("/api/v1/profiles/") - 9);
    auto prof = store_.GetProfile(pid);
    if (!prof) {
      SendHttpJson(fd, 404, "Not Found", "{\"error\":\"Profile not found\"}");
    } else {
      auto rep = ValidateProfileRecord(*prof, LoadBuiltinAnchors("tools/capture/samples"));
      std::ostringstream out;
      out << "{\"valid\":" << (rep.valid ? "true" : "false")
          << ",\"profile_id\":\"" << JsonEscape(rep.profile_id)
          << "\",\"errors\":[";
      for (std::size_t i = 0; i < rep.errors.size(); ++i) {
        if (i > 0) out << ",";
        out << "\"" << JsonEscape(rep.errors[i]) << "\"";
      }
      out << "],\"warnings\":[";
      for (std::size_t i = 0; i < rep.warnings.size(); ++i) {
        if (i > 0) out << ",";
        out << "\"" << JsonEscape(rep.warnings[i]) << "\"";
      }
      out << "]}";
      SendHttpJson(fd, 200, "OK", out.str());
    }
    return;
  }
  if (method == "GET" && path.rfind("/api/v1/profiles/", 0) == 0 &&
             path.size() > std::strlen("/api/v1/profiles/") + 7 &&
             path.substr(path.size() - 7) == "/bundle") {
    std::string pid = path.substr(std::strlen("/api/v1/profiles/"),
                                  path.size() - std::strlen("/api/v1/profiles/") - 7);
    auto prof = store_.GetProfile(pid);
    if (!prof) {
      SendHttpJson(fd, 404, "Not Found", "{\"error\":\"Profile not found\"}");
    } else {
      auto b = BuildProfileBundle(*prof, meta_store_.GetMeta(pid));
      std::ostringstream out;
      out << "{\"profile_id\":\"" << JsonEscape(pid)
          << "\",\"sha256\":\"" << JsonEscape(b.sha256)
          << "\",\"bundle\":" << b.json_payload << "}";
      SendHttpJson(fd, 200, "OK", out.str());
    }
    return;
  }
  if (method == "GET" && path == "/api/v1/diagnostics") {
    auto rep = RunDaemonDiagnostics(store_, ledger_, prism_engine_module_count());
    std::ostringstream out;
    out << "{\"overall_ok\":" << (rep.overall_ok ? "true" : "false")
        << ",\"engine_modules\":" << rep.engine_modules
        << ",\"verified_engines\":" << rep.verified_engines
        << ",\"tampered_engines\":" << rep.tampered_engines
        << ",\"audit_chain_valid\":" << (rep.audit_chain_valid ? "true" : "false")
        << ",\"platform\":\"" << JsonEscape(rep.platform) << "\"}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "POST" && path.rfind("/api/v1/profiles/", 0) == 0 &&
             path.size() > std::strlen("/api/v1/profiles/") + 5 &&
             path.substr(path.size() - 5) == "/meta") {
    std::string pid = path.substr(std::strlen("/api/v1/profiles/"),
                                  path.size() - std::strlen("/api/v1/profiles/") - 5);
    if (!store_.GetProfile(pid)) {
      SendHttpJson(fd, 404, "Not Found", "{\"error\":\"Profile not found\"}");
    } else {
      auto m = meta_store_.SetMeta(pid, ExtractJsonString(body, "group_name"),
                                   ExtractJsonString(body, "tags_csv"),
                                   ExtractJsonString(body, "notes"));
      std::ostringstream out;
      out << "{\"profile_id\":\"" << JsonEscape(m.profile_id)
          << "\",\"group_name\":\"" << JsonEscape(m.group_name)
          << "\",\"tags_csv\":\"" << JsonEscape(m.tags_csv)
          << "\",\"notes\":\"" << JsonEscape(m.notes) << "\"}";
      SendHttpJson(fd, 200, "OK", out.str());
    }
    return;
  }
  if (method == "GET" && path.rfind("/api/v1/profiles/", 0) == 0 &&
             path.size() > std::strlen("/api/v1/profiles/") + 5 &&
             path.substr(path.size() - 5) == "/meta") {
    std::string pid = path.substr(std::strlen("/api/v1/profiles/"),
                                  path.size() - std::strlen("/api/v1/profiles/") - 5);
    auto m = meta_store_.GetMeta(pid);
    if (!m) {
      SendHttpJson(fd, 404, "Not Found", "{\"error\":\"Profile metadata not found\"}");
    } else {
      std::ostringstream out;
      out << "{\"profile_id\":\"" << JsonEscape(m->profile_id)
          << "\",\"group_name\":\"" << JsonEscape(m->group_name)
          << "\",\"tags_csv\":\"" << JsonEscape(m->tags_csv)
          << "\",\"notes\":\"" << JsonEscape(m->notes) << "\"}";
      SendHttpJson(fd, 200, "OK", out.str());
    }
    return;
  }
  if (method == "GET" && path == "/api/v1/stats") {
    auto st = ComputeDaemonStats(store_, relays_, launcher_, captures_, ledger_);
    std::ostringstream out;
    out << "{\"profiles_total\":" << st.profiles_total
        << ",\"chromium_profiles\":" << st.chromium_profiles
        << ",\"gecko_profiles\":" << st.gecko_profiles
        << ",\"registered_engines\":" << st.registered_engines
        << ",\"active_relays\":" << st.active_relays
        << ",\"running_processes\":" << st.running_processes
        << ",\"stored_captures\":" << st.stored_captures
        << ",\"audit_chain_valid\":" << (st.audit_chain_valid ? "true" : "false") << "}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "POST" && path == "/api/v1/vault/parse-cookies") {
    std::string raw_txt = ExtractJsonString(body, "netscape_text");
    auto res = ParseNetscapeCookies(raw_txt);
    std::ostringstream out;
    out << "{\"count\":" << res.cookies.size()
        << ",\"skipped_lines\":" << res.skipped_lines
        << ",\"cookies\":[";
    for (std::size_t i = 0; i < res.cookies.size(); ++i) {
      if (i > 0) out << ",";
      out << "{\"domain\":\"" << JsonEscape(res.cookies[i].domain)
          << "\",\"path\":\"" << JsonEscape(res.cookies[i].path)
          << "\",\"secure\":" << (res.cookies[i].secure ? "true" : "false")
          << ",\"expires\":" << res.cookies[i].expires
          << ",\"name\":\"" << JsonEscape(res.cookies[i].name)
          << "\",\"value\":\"" << JsonEscape(res.cookies[i].value) << "\"}";
    }
    out << "]}";
    SendHttpJson(fd, 200, "OK", out.str());
    return;
  }
  if (method == "POST" && path == "/api/v1/vault/totp") {
    std::string secret = ExtractJsonString(body, "secret");
    auto res = GenerateTotpRfc6238(secret);
    if (!res.ok) {
      SendHttpJson(fd, 400, "Bad Request", "{\"error\":\"" + JsonEscape(res.error) + "\"}");
    } else {
      std::ostringstream out;
      out << "{\"code\":\"" << JsonEscape(res.code)
          << "\",\"remaining_seconds\":" << res.remaining_seconds << "}";
      SendHttpJson(fd, 200, "OK", out.str());
    }
    return;
  }
  if (method == "POST" && path == "/api/v1/vault/encrypt") {
    std::string pt = ExtractJsonString(body, "plaintext");
    std::string pw = ExtractJsonString(body, "passphrase");
    auto env = EncryptAes256Gcm(pt, pw);
    if (!env) {
      SendHttpJson(fd, 400, "Bad Request", "{\"error\":\"Missing plaintext or passphrase\"}");
    } else {
      std::ostringstream out;
      out << "{\"alg\":\"AES-256-GCM\",\"kdf\":\"PBKDF2-HMAC-SHA256\",\"iterations\":200000,"
          << "\"salt_hex\":\"" << env->salt_hex << "\","
          << "\"iv_hex\":\"" << env->iv_hex << "\","
          << "\"tag_hex\":\"" << env->tag_hex << "\","
          << "\"ciphertext_hex\":\"" << env->ciphertext_hex << "\"}";
      SendHttpJson(fd, 200, "OK", out.str());
    }
    return;
  }
  if (method == "POST" && path == "/api/v1/vault/decrypt") {
    EncryptedEnvelope env;
    env.salt_hex = ExtractJsonString(body, "salt_hex");
    env.iv_hex = ExtractJsonString(body, "iv_hex");
    env.tag_hex = ExtractJsonString(body, "tag_hex");
    env.ciphertext_hex = ExtractJsonString(body, "ciphertext_hex");
    std::string pw = ExtractJsonString(body, "passphrase");
    auto pt = DecryptAes256Gcm(env, pw);
    if (!pt) {
      SendHttpJson(fd, 401, "Unauthorized",
                   "{\"error\":\"Decryption or GCM authentication failed\"}");
    } else {
      SendHttpJson(fd, 200, "OK", "{\"plaintext\":\"" + JsonEscape(*pt) + "\"}");
    }
    return;
  }
  SendHttpJson(fd, 404, "Not Found", "{\"error\":\"Endpoint not found\"}");

}

}  // namespace prismd
