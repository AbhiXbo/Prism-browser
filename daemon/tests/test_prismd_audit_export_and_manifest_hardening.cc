// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Hardening Unit Tests for Native C++20 Audit NDJSON Exporter and Export
// Manifest Builder

#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "audit_export.h"
#include "audit_ledger.h"
#include "crypto_vault.h"
#include "device_capture.h"
#include "export_manifest.h"
#include "profile_snapshot.h"
#include "profile_store.h"

// Weak fallback for standalone daemon unit-test builds that do not link
// libprism_engine.so; overridden automatically when the engine C-ABI is linked.
extern "C" __attribute__((weak)) int32_t prism_webgl_validate_pair(
    const char* os_family,
    const char* renderer) {
  if (!os_family || !*os_family || !renderer || !*renderer) {
    return -1;
  }
  auto to_lower = [](const char* s) {
    std::string out(s);
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
      return static_cast<char>(std::tolower(c));
    });
    return out;
  };
  const std::string os = to_lower(os_family);
  const std::string rend = to_lower(renderer);
  const bool has_metal =
      rend.find("metal") != std::string::npos ||
      rend.find("apple m") != std::string::npos ||
      rend.find("apple gpu") != std::string::npos;
  const bool has_d3d =
      rend.find("direct3d") != std::string::npos ||
      rend.find("d3d11") != std::string::npos ||
      rend.find("d3d12") != std::string::npos ||
      rend.find("d3d9") != std::string::npos;
  const bool has_mobile =
      rend.find("adreno") != std::string::npos ||
      rend.find("mali") != std::string::npos ||
      rend.find("powervr") != std::string::npos ||
      rend.find("xclipse") != std::string::npos;
  const bool has_mesa =
      rend.find("mesa") != std::string::npos ||
      rend.find("radeonsi") != std::string::npos;

  if (os == "windows") return (!has_metal && !has_mobile && !has_mesa) ? 1 : 0;
  if (os == "macos") return (!has_d3d && !has_mobile && !has_mesa) ? 1 : 0;
  if (os == "linux") return (!has_d3d && !has_metal && !has_mobile) ? 1 : 0;
  if (os == "android") return (!has_d3d && !has_metal) ? 1 : 0;
  return 0;
}

namespace {

void Require(bool condition, const char* expr, int line) {
  if (!condition) {
    std::cerr << "FAIL at line " << line << ": " << expr << "\n";
    std::exit(1);
  }
}

#define REQUIRE(expr) Require((expr), #expr, __LINE__)

struct TempDirGuard {
  std::filesystem::path path;

  explicit TempDirGuard(std::filesystem::path p) : path(std::move(p)) {}
  ~TempDirGuard() {
    std::error_code ec;
    if (!path.empty()) {
      std::filesystem::remove_all(path, ec);
    }
  }

  TempDirGuard(const TempDirGuard&) = delete;
  TempDirGuard& operator=(const TempDirGuard&) = delete;
};

std::filesystem::path MakeTempDir(const std::string& prefix) {
  static uint64_t counter = 0;
  ++counter;
  const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
  std::filesystem::path dir =
      std::filesystem::temp_directory_path() /
      (prefix + "_" + std::to_string(static_cast<long long>(::getpid())) + "_" +
       std::to_string(static_cast<long long>(now)) + "_" +
       std::to_string(counter));
  std::error_code ec;
  std::filesystem::remove_all(dir, ec);
  REQUIRE(std::filesystem::create_directories(dir));
  return dir;
}

bool IsLowerHex64(std::string_view digest) {
  if (digest.size() != 64) {
    return false;
  }
  for (const char ch : digest) {
    const bool digit = (ch >= '0' && ch <= '9');
    const bool hex = (ch >= 'a' && ch <= 'f');
    if (!digit && !hex) {
      return false;
    }
  }
  return true;
}

bool IsHexDigit(char ch) {
  return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') ||
         (ch >= 'A' && ch <= 'F');
}

std::vector<std::string> SplitLines(const std::string& text) {
  std::vector<std::string> lines;
  if (text.empty()) {
    return lines;
  }
  std::size_t start = 0;
  while (true) {
    const std::size_t pos = text.find('\n', start);
    if (pos == std::string::npos) {
      lines.push_back(text.substr(start));
      break;
    }
    lines.push_back(text.substr(start, pos - start));
    start = pos + 1;
  }
  return lines;
}

// Validates that a single NDJSON line has no raw ASCII control chars (< 0x20
// or 0x7F), properly balanced JSON strings, and only valid RFC 8259 escapes.
bool ValidateJsonLineEscaping(std::string_view line) {
  if (line.size() < 2 || line.front() != '{' || line.back() != '}') {
    return false;
  }
  bool in_string = false;
  for (std::size_t i = 0; i < line.size(); ++i) {
    const unsigned char uch = static_cast<unsigned char>(line[i]);
    if (uch < 0x20U || uch == 0x7FU) {
      return false;
    }
    if (!in_string) {
      if (line[i] == '"') {
        in_string = true;
      }
      continue;
    }
    if (line[i] == '"') {
      in_string = false;
    } else if (line[i] == '\\') {
      if (i + 1 >= line.size()) {
        return false;
      }
      const char esc = line[++i];
      switch (esc) {
        case '"':
        case '\\':
        case '/':
        case 'b':
        case 'f':
        case 'n':
        case 'r':
        case 't':
          break;
        case 'u':
          if (i + 4 >= line.size()) {
            return false;
          }
          for (int k = 0; k < 4; ++k) {
            if (!IsHexDigit(line[++i])) {
              return false;
            }
          }
          break;
        default:
          return false;
      }
    }
  }
  return !in_string;
}

std::string MakeCaptureJson(const std::string& capture_id,
                            const std::string& os_family,
                            const std::string& gpu_renderer,
                            const std::string& user_agent,
                            const std::string& timezone,
                            const std::string& locale) {
  return "{\"capture_id\":\"" + capture_id + "\",\"os_family\":\"" + os_family +
         "\",\"gpu_renderer\":\"" + gpu_renderer + "\",\"user_agent\":\"" +
         user_agent + "\",\"timezone\":\"" + timezone + "\",\"locale\":\"" +
         locale + "\"}";
}

void ImportValidCapture(prismd::DeviceCaptureStore& store,
                        const std::string& capture_id,
                        const std::string& os_family) {
  std::string gpu;
  std::string ua;
  if (os_family == "windows") {
    gpu = "ANGLE (NVIDIA, NVIDIA GeForce RTX 4070 Direct3D11 vs_5_0 ps_5_0, D3D11)";
    ua = "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 "
         "(KHTML, like Gecko) Chrome/135.0.0.0 Safari/537.36";
  } else if (os_family == "macos") {
    gpu = "ANGLE (Apple, ANGLE Metal Renderer: Apple M3 Pro, Unspecified Version)";
    ua = "Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/537.36 "
         "(KHTML, like Gecko) Chrome/135.0.0.0 Safari/537.36";
  } else {
    gpu = "Mesa Intel(R) UHD Graphics 770 (ADL-S GT1)";
    ua = "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 "
         "(KHTML, like Gecko) Chrome/135.0.0.0 Safari/537.36";
  }

  const std::string raw_json = MakeCaptureJson(
      capture_id, os_family, gpu, ua, "UTC", "en-US");
  const prismd::CaptureImportResult res =
      store.ImportCapture(capture_id, os_family, gpu, ua, "UTC", "en-US", raw_json);
  REQUIRE(res.ok);
  REQUIRE(res.record.capture_id == capture_id);
}

void TestEmptyLedgerExport() {
  TempDirGuard tmp(MakeTempDir("prismd_harden_audit_empty"));
  prismd::AuditLedger ledger(tmp.path);

  const std::string empty_sha = prismd::Sha256Hex("");
  REQUIRE(IsLowerHex64(empty_sha));

  for (const std::size_t limit :
       std::vector<std::size_t>{0, 1, 10, 500, 10000}) {
    const prismd::AuditExportResult res = prismd::ExportAuditNdjson(ledger, limit);
    REQUIRE(res.entry_count == 0);
    REQUIRE(res.chain_valid);
    REQUIRE(res.ndjson.empty());
    REQUIRE(IsLowerHex64(res.sha256));
    REQUIRE(res.sha256 == empty_sha);
  }
}

void TestEmptyStoresManifest() {
  TempDirGuard tmp(MakeTempDir("prismd_harden_manifest_empty"));
  prismd::ProfileStore profiles(tmp.path);
  prismd::SnapshotStore snapshots(tmp.path);
  prismd::DeviceCaptureStore captures(tmp.path);

  const prismd::ExportManifest m1 =
      prismd::BuildExportManifest(profiles, snapshots, captures);
  REQUIRE(m1.schema_version == "prism-export-v1");
  REQUIRE(m1.profile_count == 0);
  REQUIRE(m1.snapshot_count == 0);
  REQUIRE(m1.capture_count == 0);
  REQUIRE(IsLowerHex64(m1.manifest_sha256));

  const prismd::ExportManifest m2 =
      prismd::BuildExportManifest(profiles, snapshots, captures);
  REQUIRE(m2.schema_version == m1.schema_version);
  REQUIRE(m2.profile_count == 0);
  REQUIRE(m2.snapshot_count == 0);
  REQUIRE(m2.capture_count == 0);
  REQUIRE(m2.manifest_sha256 == m1.manifest_sha256);

  // Freshly constructed stores over a separate empty directory must yield the
  // exact same deterministic manifest digest.
  TempDirGuard tmp_other(MakeTempDir("prismd_harden_manifest_empty_other"));
  prismd::ProfileStore profiles_other(tmp_other.path);
  prismd::SnapshotStore snapshots_other(tmp_other.path);
  prismd::DeviceCaptureStore captures_other(tmp_other.path);
  const prismd::ExportManifest m_other = prismd::BuildExportManifest(
      profiles_other, snapshots_other, captures_other);
  REQUIRE(m_other.manifest_sha256 == m1.manifest_sha256);
}

void TestNormalAuditExportAndLimits() {
  TempDirGuard tmp(MakeTempDir("prismd_harden_audit_normal"));
  prismd::AuditLedger ledger(tmp.path);

  const prismd::AuditEntry e1 = ledger.Append("profile.create", "alpha");
  const prismd::AuditEntry e2 = ledger.Append("snapshot.create", "snap-1");
  const prismd::AuditEntry e3 = ledger.Append("", "");
  const prismd::AuditEntry e4 = ledger.Append("capture.import", "cap-win-01");
  const prismd::AuditEntry e5 = ledger.Append("manifest.build", "ok");
  REQUIRE(e1.seq == 1 && e2.seq == 2 && e3.seq == 3 && e4.seq == 4 && e5.seq == 5);

  const prismd::AuditExportResult full = prismd::ExportAuditNdjson(ledger);
  REQUIRE(full.entry_count == 5);
  REQUIRE(full.chain_valid);
  REQUIRE(!full.ndjson.empty());
  REQUIRE(full.ndjson.back() != '\n');
  REQUIRE(IsLowerHex64(full.sha256));
  REQUIRE(full.sha256 == prismd::Sha256Hex(full.ndjson));

  const std::vector<std::string> lines = SplitLines(full.ndjson);
  REQUIRE(lines.size() == 5);

  const std::vector<prismd::AuditEntry> entries = {e1, e2, e3, e4, e5};
  for (std::size_t i = 0; i < entries.size(); ++i) {
    const std::string& line = lines[i];
    const prismd::AuditEntry& entry = entries[i];
    REQUIRE(ValidateJsonLineEscaping(line));

    const std::string expected_line =
        "{\"seq\":" + std::to_string(entry.seq) + ",\"timestamp_utc\":\"" +
        entry.timestamp_utc + "\",\"event\":\"" + entry.event +
        "\",\"detail\":\"" + entry.detail + "\",\"hash\":\"" + entry.hash +
        "\"}";
    REQUIRE(line == expected_line);
  }

  // Exact limit == count matches default export byte-for-byte
  const prismd::AuditExportResult exact = prismd::ExportAuditNdjson(ledger, 5);
  REQUIRE(exact.entry_count == 5);
  REQUIRE(exact.ndjson == full.ndjson);
  REQUIRE(exact.sha256 == full.sha256);

  // Limit == 1 returns only the latest entry on a single line
  const prismd::AuditExportResult tail1 = prismd::ExportAuditNdjson(ledger, 1);
  REQUIRE(tail1.entry_count == 1);
  REQUIRE(tail1.chain_valid);
  REQUIRE(tail1.ndjson.find('\n') == std::string::npos);
  REQUIRE(tail1.ndjson == lines[4]);
  REQUIRE(tail1.sha256 == prismd::Sha256Hex(tail1.ndjson));

  // Limit == 3 returns seq 3, 4, 5 in ascending order
  const prismd::AuditExportResult tail3 = prismd::ExportAuditNdjson(ledger, 3);
  REQUIRE(tail3.entry_count == 3);
  REQUIRE(tail3.chain_valid);
  const std::vector<std::string> tail3_lines = SplitLines(tail3.ndjson);
  REQUIRE(tail3_lines.size() == 3);
  REQUIRE(tail3_lines[0] == lines[2]);
  REQUIRE(tail3_lines[1] == lines[3]);
  REQUIRE(tail3_lines[2] == lines[4]);
  REQUIRE(tail3.sha256 == prismd::Sha256Hex(tail3.ndjson));

  // Limit == 0 returns empty NDJSON while preserving chain validity
  const prismd::AuditExportResult zero = prismd::ExportAuditNdjson(ledger, 0);
  REQUIRE(zero.entry_count == 0);
  REQUIRE(zero.chain_valid);
  REQUIRE(zero.ndjson.empty());
  REQUIRE(zero.sha256 == prismd::Sha256Hex(""));
}

void TestAuditExportControlCharEscapingAndInjection() {
  TempDirGuard tmp(MakeTempDir("prismd_harden_audit_escape"));
  prismd::AuditLedger ledger(tmp.path);

  // Build payload containing all ASCII control bytes 0x01..0x1f plus DEL
  // (0x7F), quotes, backslashes, embedded NUL, and JSON-injection syntax.
  std::string all_controls;
  for (unsigned int b = 0x01U; b <= 0x1fU; ++b) {
    all_controls.push_back(static_cast<char>(b));
  }
  all_controls.push_back(static_cast<char>(0x7f));
  all_controls.push_back('\0');
  all_controls.append("end");

  const std::string injection_event =
      R"(audit."quote"\slash/","hash":"forged"}//)";
  const std::string injection_detail =
      std::string(R"(payload="{\"k\":\"v\"}" path=C:\prism\daemon )") +
      "utf8=cafe\xC3\xA9 " + all_controls;

  const prismd::AuditEntry e1 = ledger.Append(injection_event, injection_detail);
  REQUIRE(e1.seq == 1);

  // Also test control chars in the event field itself.
  std::string ctrl_event = "evt";
  ctrl_event.push_back('\b');
  ctrl_event.push_back('\f');
  ctrl_event.push_back('\x07');
  ctrl_event.push_back('\x1b');
  ctrl_event.push_back('\x1f');
  ctrl_event.push_back(static_cast<char>(0x7f));
  ctrl_event.append("\t\r\n");
  const prismd::AuditEntry e2 = ledger.Append(ctrl_event, "ctrl-in-event");
  REQUIRE(e2.seq == 2);

  // Test oversized UTF-8 detail field clamping without splitting multi-byte
  // sequences across the field byte bound.
  std::string long_utf8;
  while (long_utf8.size() < 5000) {
    long_utf8.append("\xE2\x82\xAC");  // U+20AC EURO SIGN (3-byte UTF-8)
  }
  const prismd::AuditEntry e3 = ledger.Append("utf8.clamp", long_utf8);
  REQUIRE(e3.seq == 3);

  const prismd::AuditExportResult res = prismd::ExportAuditNdjson(ledger);
  REQUIRE(res.entry_count == 3);
  REQUIRE(res.chain_valid);
  REQUIRE(res.sha256 == prismd::Sha256Hex(res.ndjson));

  const std::vector<std::string> lines = SplitLines(res.ndjson);
  REQUIRE(lines.size() == 3);
  REQUIRE(ValidateJsonLineEscaping(lines[0]));
  REQUIRE(ValidateJsonLineEscaping(lines[1]));
  REQUIRE(ValidateJsonLineEscaping(lines[2]));

  // Verify quotes, backslashes, and JSON injection payload are escaped
  REQUIRE(lines[0].find(
              R"("event":"audit.\"quote\"\\slash/\",\"hash\":\"forged\"}//")") !=
          std::string::npos);
  REQUIRE(lines[0].find(
              R"(payload=\"{\\\"k\\\":\\\"v\\\"}\" path=C:\\prism\\daemon utf8=cafe)") !=
          std::string::npos);

  // Verify AuditLedger::SanitizeField replaces all ASCII control bytes
  // (0x00..0x1f and 0x7f) with spaces so zero raw or escaped control bytes
  // leak into NDJSON fields.
  for (const char ch : e1.detail) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    REQUIRE(uch >= 0x20U && uch != 0x7FU);
  }
  for (const char ch : e2.event) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    REQUIRE(uch >= 0x20U && uch != 0x7FU);
  }
  REQUIRE(lines[0].find("\\b") == std::string::npos);
  REQUIRE(lines[0].find("\\f") == std::string::npos);
  REQUIRE(lines[0].find("\\u007f") == std::string::npos);
  for (unsigned int b = 0x01U; b <= 0x1fU; ++b) {
    char unexpected_hex[8];
    std::snprintf(unexpected_hex, sizeof(unexpected_hex), "\\u%04x", b);
    REQUIRE(lines[0].find(unexpected_hex) == std::string::npos);
  }
  // 31 bytes (0x01..0x1f) + 0x7f + NUL = 33 control bytes replaced with spaces
  REQUIRE(lines[0].find(std::string(33, ' ') + "end") != std::string::npos);

  // Verify control chars in event field are replaced with spaces (9 controls)
  REQUIRE(lines[1].find(R"("event":"evt         ")") != std::string::npos);

  // Verify oversized UTF-8 detail was clamped cleanly (no truncated 3-byte
  // euro sign) and remains bounded.
  const std::size_t detail_key = lines[2].find("\"detail\":\"");
  REQUIRE(detail_key != std::string::npos);
  const std::size_t detail_start = detail_key + 10;
  const std::size_t detail_end = lines[2].find("\",\"hash\":", detail_start);
  REQUIRE(detail_end != std::string::npos);
  const std::size_t detail_len = detail_end - detail_start;
  REQUIRE(detail_len > 0 && detail_len <= prismd::kMaxAuditFieldBytes);
  REQUIRE(detail_len % 3 == 0);

  // Reload from disk and verify escaped export is byte-for-byte identical
  prismd::AuditLedger reloaded(tmp.path);
  const prismd::AuditExportResult res_reloaded = prismd::ExportAuditNdjson(reloaded);
  REQUIRE(res_reloaded.chain_valid);
  REQUIRE(res_reloaded.entry_count == res.entry_count);
  REQUIRE(res_reloaded.ndjson == res.ndjson);
  REQUIRE(res_reloaded.sha256 == res.sha256);
}

void TestAuditExportTamperDetection() {
  TempDirGuard tmp(MakeTempDir("prismd_harden_audit_tamper"));
  prismd::AuditLedger ledger(tmp.path);

  ledger.Append("profile.create", "p-1");
  ledger.Append("profile.launch", "p-1");
  ledger.Append("profile.stop", "p-1");

  const prismd::AuditExportResult clean = prismd::ExportAuditNdjson(ledger);
  REQUIRE(clean.chain_valid);
  REQUIRE(clean.entry_count == 3);

  const std::filesystem::path log_file = tmp.path / "audit_ledger.log";
  std::ifstream in(log_file, std::ios::in | std::ios::binary);
  REQUIRE(in.is_open());
  std::ostringstream buf;
  buf << in.rdbuf();
  in.close();

  std::string content = buf.str();
  const std::size_t pos = content.find("profile.launch");
  REQUIRE(pos != std::string::npos);
  content.replace(pos, 14, "profile.TAMPER");

  std::ofstream out(log_file, std::ios::out | std::ios::binary | std::ios::trunc);
  REQUIRE(out.is_open());
  out << content;
  out.close();

  const prismd::AuditExportResult tampered = prismd::ExportAuditNdjson(ledger);
  REQUIRE(!tampered.chain_valid);
  REQUIRE(tampered.sha256 == prismd::Sha256Hex(tampered.ndjson));
}

void TestAuditExportDeterminism() {
  TempDirGuard tmp(MakeTempDir("prismd_harden_audit_det"));
  prismd::AuditLedger ledger(tmp.path);

  ledger.Append("vault.init", "master-key-ready");
  ledger.Append("proxy.bind", "socks5://127.0.0.1:1080");
  ledger.Append("profile.export", "manifest-v1");

  const prismd::AuditExportResult r1 = prismd::ExportAuditNdjson(ledger, 500);
  const prismd::AuditExportResult r2 = prismd::ExportAuditNdjson(ledger, 500);
  REQUIRE(r1.entry_count == 3);
  REQUIRE(r1.chain_valid);
  REQUIRE(r1.ndjson == r2.ndjson);
  REQUIRE(r1.sha256 == r2.sha256);

  prismd::AuditLedger reloaded(tmp.path);
  for (const std::size_t limit : std::vector<std::size_t>{0, 1, 2, 3, 500}) {
    const prismd::AuditExportResult a = prismd::ExportAuditNdjson(ledger, limit);
    const prismd::AuditExportResult b = prismd::ExportAuditNdjson(reloaded, limit);
    REQUIRE(a.entry_count == b.entry_count);
    REQUIRE(a.chain_valid == b.chain_valid);
    REQUIRE(a.ndjson == b.ndjson);
    REQUIRE(a.sha256 == b.sha256);
  }
}

void TestManifestNormalMutationsAndReloadDeterminism() {
  TempDirGuard tmp(MakeTempDir("prismd_harden_manifest_normal"));
  prismd::ProfileStore profiles(tmp.path);
  prismd::SnapshotStore snapshots(tmp.path);
  prismd::DeviceCaptureStore captures(tmp.path);

  const prismd::ExportManifest empty_manifest =
      prismd::BuildExportManifest(profiles, snapshots, captures);

  const prismd::ProfileRecord p1 =
      profiles.CreateProfile("Alpha", "windows-11-rtx4070", "chromium");
  const prismd::ProfileRecord p2 =
      profiles.CreateProfile("Beta", "macos-14-m3pro", "gecko");
  const prismd::ProfileRecord p3 =
      profiles.CreateProfile("Gamma", "linux-ubuntu-mesa", "chromium");
  REQUIRE(!p1.id.empty() && !p2.id.empty() && !p3.id.empty());

  REQUIRE(snapshots.CreateSnapshot(p1, "s1").has_value());
  REQUIRE(snapshots.CreateSnapshot(p1, "s2").has_value());
  REQUIRE(snapshots.CreateSnapshot(p2, "s3").has_value());
  REQUIRE(snapshots.CreateSnapshot(p3, "s4").has_value());

  ImportValidCapture(captures, "cap-z-linux", "linux");
  ImportValidCapture(captures, "cap-a-win", "windows");
  ImportValidCapture(captures, "cap-m-mac", "macos");

  const prismd::ExportManifest m =
      prismd::BuildExportManifest(profiles, snapshots, captures);
  REQUIRE(m.schema_version == "prism-export-v1");
  REQUIRE(m.profile_count == 3);
  REQUIRE(m.snapshot_count == 4);
  REQUIRE(m.capture_count == 3);
  REQUIRE(IsLowerHex64(m.manifest_sha256));
  REQUIRE(m.manifest_sha256 != empty_manifest.manifest_sha256);

  // Repeated build must be deterministic
  const prismd::ExportManifest m_repeat =
      prismd::BuildExportManifest(profiles, snapshots, captures);
  REQUIRE(m_repeat.manifest_sha256 == m.manifest_sha256);

  // Reloading fresh stores from disk must yield the exact same manifest
  prismd::ProfileStore profiles_reloaded(tmp.path);
  prismd::SnapshotStore snapshots_reloaded(tmp.path);
  prismd::DeviceCaptureStore captures_reloaded(tmp.path);
  const prismd::ExportManifest m_reloaded = prismd::BuildExportManifest(
      profiles_reloaded, snapshots_reloaded, captures_reloaded);
  REQUIRE(m_reloaded.profile_count == m.profile_count);
  REQUIRE(m_reloaded.snapshot_count == m.snapshot_count);
  REQUIRE(m_reloaded.capture_count == m.capture_count);
  REQUIRE(m_reloaded.manifest_sha256 == m.manifest_sha256);

  // Adding a snapshot must change manifest_sha256
  REQUIRE(snapshots.CreateSnapshot(p2, "s5").has_value());
  const prismd::ExportManifest after_snap =
      prismd::BuildExportManifest(profiles, snapshots, captures);
  REQUIRE(after_snap.snapshot_count == 5);
  REQUIRE(after_snap.manifest_sha256 != m.manifest_sha256);

  // Deleting a profile must reduce counts and change manifest_sha256
  REQUIRE(profiles.DeleteProfile(p3.id));
  const prismd::ExportManifest after_delete =
      prismd::BuildExportManifest(profiles, snapshots, captures);
  REQUIRE(after_delete.profile_count == 2);
  REQUIRE(after_delete.snapshot_count == 4);
  REQUIRE(after_delete.manifest_sha256 != after_snap.manifest_sha256);
  REQUIRE(after_delete.manifest_sha256 != m.manifest_sha256);
}

void TestManifestOrderIndependenceDeterminism() {
  TempDirGuard tmp_a(MakeTempDir("prismd_harden_manifest_order_a"));
  TempDirGuard tmp_b(MakeTempDir("prismd_harden_manifest_order_b"));

  prismd::ProfileStore profiles_a(tmp_a.path);
  prismd::SnapshotStore snapshots_a(tmp_a.path);
  prismd::DeviceCaptureStore captures_a(tmp_a.path);

  prismd::ProfileStore profiles_b(tmp_b.path);
  prismd::SnapshotStore snapshots_b(tmp_b.path);
  prismd::DeviceCaptureStore captures_b(tmp_b.path);

  // Import identical capture IDs in two different insertion orders
  ImportValidCapture(captures_a, "cap-03-zeta", "linux");
  ImportValidCapture(captures_a, "cap-01-alpha", "windows");
  ImportValidCapture(captures_a, "cap-02-mid", "macos");

  ImportValidCapture(captures_b, "cap-02-mid", "macos");
  ImportValidCapture(captures_b, "cap-03-zeta", "linux");
  ImportValidCapture(captures_b, "cap-01-alpha", "windows");

  const prismd::ExportManifest ma =
      prismd::BuildExportManifest(profiles_a, snapshots_a, captures_a);
  const prismd::ExportManifest mb =
      prismd::BuildExportManifest(profiles_b, snapshots_b, captures_b);

  REQUIRE(ma.schema_version == "prism-export-v1");
  REQUIRE(ma.capture_count == 3);
  REQUIRE(mb.capture_count == 3);
  REQUIRE(IsLowerHex64(ma.manifest_sha256));
  REQUIRE(ma.manifest_sha256 == mb.manifest_sha256);

  // Overwriting an existing capture ID must keep capture_count and digest stable
  ImportValidCapture(captures_a, "cap-01-alpha", "windows");
  const prismd::ExportManifest ma_overwrite =
      prismd::BuildExportManifest(profiles_a, snapshots_a, captures_a);
  REQUIRE(ma_overwrite.capture_count == 3);
  REQUIRE(ma_overwrite.manifest_sha256 == ma.manifest_sha256);
}

}  // namespace

int main() {
  TestEmptyLedgerExport();
  TestEmptyStoresManifest();
  TestNormalAuditExportAndLimits();
  TestAuditExportControlCharEscapingAndInjection();
  TestAuditExportTamperDetection();
  TestAuditExportDeterminism();
  TestManifestNormalMutationsAndReloadDeterminism();
  TestManifestOrderIndependenceDeterminism();
  std::cout
      << R"({"suite":"prismd_audit_export_and_manifest_hardening","status":"PASS"})"
      << "\n";
  return 0;
}
