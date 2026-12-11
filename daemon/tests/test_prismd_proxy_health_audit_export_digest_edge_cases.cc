// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Edge-Case Unit Tests for FleetProxyHealth, ProxyCoverageAudit,
// AuditExportNdjson, and FleetAuditDigest

#include "../src/audit/audit_export.h"
#include "../src/audit/audit_ledger.h"
#include "../src/vault/crypto_vault.h"
#include "../src/audit/fleet_audit_digest.h"
#include "../src/audit/fleet_proxy_health.h"
#include "../src/profiles/profile_store.h"
#include "../src/network/proxy_audit.h"
#include "../src/network/proxy_relay.h"

#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

void Require(bool condition, const char* expr, int line) {
  if (!condition) {
    std::cerr << "FAIL at line " << line << ": " << expr << '\n';
    std::exit(1);
  }
}

#define PRISM_REQUIRE(cond) Require((cond), #cond, __LINE__)

bool HasRawControlCharLt0x20(std::string_view text) {
  for (const char ch : text) {
    const unsigned char uc = static_cast<unsigned char>(ch);
    if (uc < 0x20U) {
      return true;
    }
  }
  return false;
}

bool HasRawControlCharOrDel(std::string_view text) {
  for (const char ch : text) {
    const unsigned char uc = static_cast<unsigned char>(ch);
    if (uc < 0x20U || uc == 0x7FU) {
      return true;
    }
  }
  return false;
}

bool ContainsNaNOrInfToken(std::string_view json) {
  std::string lower;
  lower.reserve(json.size());
  for (const char ch : json) {
    if (ch >= 'A' && ch <= 'Z') {
      lower.push_back(static_cast<char>(ch - 'A' + 'a'));
    } else {
      lower.push_back(ch);
    }
  }
  return lower.find("nan") != std::string::npos ||
         lower.find("inf") != std::string::npos;
}

// Strict RFC 8259 JSON validator for verifying serialized outputs.
class StrictJsonValidator {
 public:
  explicit StrictJsonValidator(std::string_view input) : input_(input) {}

  bool Validate() {
    SkipWs();
    if (!ParseValue()) {
      return false;
    }
    SkipWs();
    return pos_ == input_.size();
  }

 private:
  void SkipWs() {
    while (pos_ < input_.size()) {
      const char ch = input_[pos_];
      if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') {
        ++pos_;
      } else {
        break;
      }
    }
  }

  static bool IsHexDigit(char ch) {
    return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') ||
           (ch >= 'A' && ch <= 'F');
  }

  bool ParseValue() {
    if (pos_ >= input_.size()) {
      return false;
    }
    const char ch = input_[pos_];
    if (ch == '{') {
      return ParseObject();
    }
    if (ch == '[') {
      return ParseArray();
    }
    if (ch == '"') {
      return ParseString();
    }
    if (ch == 't') {
      return ConsumeLiteral("true");
    }
    if (ch == 'f') {
      return ConsumeLiteral("false");
    }
    if (ch == 'n') {
      return ConsumeLiteral("null");
    }
    if (ch == '-' || (ch >= '0' && ch <= '9')) {
      return ParseNumber();
    }
    return false;
  }

  bool ConsumeLiteral(std::string_view lit) {
    if (input_.substr(pos_, lit.size()) != lit) {
      return false;
    }
    pos_ += lit.size();
    return true;
  }

  bool ParseObject() {
    if (pos_ >= input_.size() || input_[pos_] != '{') {
      return false;
    }
    ++pos_;
    SkipWs();
    if (pos_ < input_.size() && input_[pos_] == '}') {
      ++pos_;
      return true;
    }
    while (true) {
      SkipWs();
      if (!ParseString()) {
        return false;
      }
      SkipWs();
      if (pos_ >= input_.size() || input_[pos_] != ':') {
        return false;
      }
      ++pos_;
      SkipWs();
      if (!ParseValue()) {
        return false;
      }
      SkipWs();
      if (pos_ >= input_.size()) {
        return false;
      }
      if (input_[pos_] == '}') {
        ++pos_;
        return true;
      }
      if (input_[pos_] != ',') {
        return false;
      }
      ++pos_;
    }
  }

  bool ParseArray() {
    if (pos_ >= input_.size() || input_[pos_] != '[') {
      return false;
    }
    ++pos_;
    SkipWs();
    if (pos_ < input_.size() && input_[pos_] == ']') {
      ++pos_;
      return true;
    }
    while (true) {
      SkipWs();
      if (!ParseValue()) {
        return false;
      }
      SkipWs();
      if (pos_ >= input_.size()) {
        return false;
      }
      if (input_[pos_] == ']') {
        ++pos_;
        return true;
      }
      if (input_[pos_] != ',') {
        return false;
      }
      ++pos_;
    }
  }

  bool ParseString() {
    if (pos_ >= input_.size() || input_[pos_] != '"') {
      return false;
    }
    ++pos_;
    while (pos_ < input_.size()) {
      const char ch = input_[pos_++];
      const unsigned char uc = static_cast<unsigned char>(ch);
      if (uc < 0x20U) {
        return false;
      }
      if (ch == '"') {
        return true;
      }
      if (ch == '\\') {
        if (pos_ >= input_.size()) {
          return false;
        }
        const char esc = input_[pos_++];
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
            if (pos_ + 4 > input_.size()) {
              return false;
            }
            for (std::size_t i = 0; i < 4; ++i) {
              if (!IsHexDigit(input_[pos_++])) {
                return false;
              }
            }
            break;
          default:
            return false;
        }
      }
    }
    return false;
  }

  bool ParseNumber() {
    if (pos_ < input_.size() && input_[pos_] == '-') {
      ++pos_;
    }
    if (pos_ >= input_.size()) {
      return false;
    }
    if (input_[pos_] == '0') {
      ++pos_;
    } else if (input_[pos_] >= '1' && input_[pos_] <= '9') {
      ++pos_;
      while (pos_ < input_.size() && input_[pos_] >= '0' &&
             input_[pos_] <= '9') {
        ++pos_;
      }
    } else {
      return false;
    }

    if (pos_ < input_.size() && input_[pos_] == '.') {
      ++pos_;
      if (pos_ >= input_.size() || input_[pos_] < '0' || input_[pos_] > '9') {
        return false;
      }
      while (pos_ < input_.size() && input_[pos_] >= '0' &&
             input_[pos_] <= '9') {
        ++pos_;
      }
    }

    if (pos_ < input_.size() && (input_[pos_] == 'e' || input_[pos_] == 'E')) {
      ++pos_;
      if (pos_ < input_.size() &&
          (input_[pos_] == '+' || input_[pos_] == '-')) {
        ++pos_;
      }
      if (pos_ >= input_.size() || input_[pos_] < '0' || input_[pos_] > '9') {
        return false;
      }
      while (pos_ < input_.size() && input_[pos_] >= '0' &&
             input_[pos_] <= '9') {
        ++pos_;
      }
    }
    return true;
  }

  std::string_view input_;
  std::size_t pos_ = 0;
};

bool IsValidStrictJson(std::string_view text) {
  StrictJsonValidator validator(text);
  return validator.Validate();
}

bool IsValidUtf8(std::string_view bytes) {
  std::size_t i = 0;
  while (i < bytes.size()) {
    const unsigned char c = static_cast<unsigned char>(bytes[i]);
    if (c <= 0x7FU) {
      ++i;
    } else if ((c & 0xE0U) == 0xC0U) {
      if (i + 1 >= bytes.size() ||
          (static_cast<unsigned char>(bytes[i + 1]) & 0xC0U) != 0x80U) {
        return false;
      }
      i += 2;
    } else if ((c & 0xF0U) == 0xE0U) {
      if (i + 2 >= bytes.size() ||
          (static_cast<unsigned char>(bytes[i + 1]) & 0xC0U) != 0x80U ||
          (static_cast<unsigned char>(bytes[i + 2]) & 0xC0U) != 0x80U) {
        return false;
      }
      i += 3;
    } else if ((c & 0xF8U) == 0xF0U) {
      if (i + 3 >= bytes.size() ||
          (static_cast<unsigned char>(bytes[i + 1]) & 0xC0U) != 0x80U ||
          (static_cast<unsigned char>(bytes[i + 2]) & 0xC0U) != 0x80U ||
          (static_cast<unsigned char>(bytes[i + 3]) & 0xC0U) != 0x80U) {
        return false;
      }
      i += 4;
    } else {
      return false;
    }
  }
  return true;
}

std::vector<std::string_view> SplitLines(std::string_view text) {
  std::vector<std::string_view> lines;
  if (text.empty()) {
    return lines;
  }
  std::size_t start = 0;
  while (start <= text.size()) {
    const std::size_t nl = text.find('\n', start);
    if (nl == std::string_view::npos) {
      lines.push_back(text.substr(start));
      break;
    }
    lines.push_back(text.substr(start, nl - start));
    start = nl + 1;
  }
  return lines;
}

class ScopedTempDir {
 public:
  explicit ScopedTempDir(std::string_view prefix) {
    static std::atomic<uint64_t> counter{0};
    const auto now_ns =
        std::chrono::steady_clock::now().time_since_epoch().count();
    const uint64_t seq = counter.fetch_add(1, std::memory_order_relaxed);
    std::ostringstream name;
    name << prefix << '_' << static_cast<long long>(::getpid()) << '_' << now_ns
         << '_' << seq;
    path_ = std::filesystem::temp_directory_path() / name.str();
    std::error_code ec;
    std::filesystem::create_directories(path_, ec);
    PRISM_REQUIRE(!ec);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path_, ec);
  }

  ScopedTempDir(const ScopedTempDir&) = delete;
  ScopedTempDir& operator=(const ScopedTempDir&) = delete;

  const std::filesystem::path& path() const { return path_; }

 private:
  std::filesystem::path path_;
};

void TestFleetProxyHealthEdgeCases() {
  ScopedTempDir tmp("prismd_fleet_proxy_health_edge");

  // 1. Empty profile store & empty relay pool (zero-division safety, valid JSON, no NaN/Inf).
  {
    prismd::ProfileStore empty_store(tmp.path() / "empty_store");
    prismd::ProxyRelayManager empty_relays;

    const auto h1 = prismd::BuildFleetProxyHealth(empty_store, empty_relays);
    const auto h2 = prismd::BuildFleetProxyHealth(empty_store, empty_relays);
    PRISM_REQUIRE(h1.total_profiles == 0);
    PRISM_REQUIRE(h1.profiles_with_proxy == 0);
    PRISM_REQUIRE(h1.profiles_with_active_relay == 0);
    PRISM_REQUIRE(h1.profiles_with_inactive_relay == 0);
    PRISM_REQUIRE(h1.direct_profiles == 0);
    PRISM_REQUIRE(std::isfinite(h1.active_relay_coverage_pct));
    PRISM_REQUIRE(h1.active_relay_coverage_pct == 0.0);
    PRISM_REQUIRE(h1.profiles.empty());

    const std::string j1 = prismd::FleetProxyHealthToJson(h1);
    const std::string j2 = prismd::FleetProxyHealthToJson(h2);
    PRISM_REQUIRE(j1 == j2);
    PRISM_REQUIRE(IsValidStrictJson(j1));
    PRISM_REQUIRE(!HasRawControlCharOrDel(j1));
    PRISM_REQUIRE(!ContainsNaNOrInfToken(j1));
    PRISM_REQUIRE(j1.find("\"total_profiles\":0") != std::string::npos);
    PRISM_REQUIRE(j1.find("\"active_relay_coverage_pct\":0.00") !=
                  std::string::npos);
    PRISM_REQUIRE(j1.find("\"profiles\":[]") != std::string::npos);
  }

  // 2. Populated store with empty relay pool, and all-deleted store with active relays.
  {
    prismd::ProfileStore store(tmp.path() / "profiles_only");
    (void)store.CreateProfile("Alpha", "windows-11-rtx3060", "chromium");
    (void)store.CreateProfile("Beta", "macos-14-m2", "gecko");
    prismd::ProxyRelayManager empty_relays;

    const auto h_direct = prismd::BuildFleetProxyHealth(store, empty_relays);
    PRISM_REQUIRE(h_direct.total_profiles == 2);
    PRISM_REQUIRE(h_direct.profiles_with_proxy == 0);
    PRISM_REQUIRE(h_direct.profiles_with_active_relay == 0);
    PRISM_REQUIRE(h_direct.profiles_with_inactive_relay == 0);
    PRISM_REQUIRE(h_direct.direct_profiles == 2);
    PRISM_REQUIRE(h_direct.active_relay_coverage_pct == 0.0);
    PRISM_REQUIRE(h_direct.profiles.size() == 2);
    for (const auto& entry : h_direct.profiles) {
      PRISM_REQUIRE(!entry.has_proxy);
      PRISM_REQUIRE(!entry.relay_active);
      PRISM_REQUIRE(entry.status == "direct");
    }
    const std::string j_direct = prismd::FleetProxyHealthToJson(h_direct);
    PRISM_REQUIRE(IsValidStrictJson(j_direct));
    PRISM_REQUIRE(!ContainsNaNOrInfToken(j_direct));

    prismd::ProfileStore deleted_store(tmp.path() / "deleted_only");
    const auto d1 =
        deleted_store.CreateProfile("Removed", "windows-11-rtx3060", "chromium");
    PRISM_REQUIRE(deleted_store.DeleteProfile(d1.id));

    prismd::ProxyRelayManager orphan_relays;
    PRISM_REQUIRE(orphan_relays
                      .StartRelay(prismd::ProxyRelayConfig{
                          d1.id, "http", "127.0.0.1", 18201, "", ""})
                      .has_value());
    PRISM_REQUIRE(orphan_relays
                      .StartRelay(prismd::ProxyRelayConfig{
                          "orphan-id", "socks5", "127.0.0.1", 18202, "u", "p"})
                      .has_value());

    const auto h_del =
        prismd::BuildFleetProxyHealth(deleted_store, orphan_relays);
    PRISM_REQUIRE(h_del.total_profiles == 0);
    PRISM_REQUIRE(h_del.profiles_with_proxy == 0);
    PRISM_REQUIRE(h_del.direct_profiles == 0);
    PRISM_REQUIRE(std::isfinite(h_del.active_relay_coverage_pct));
    PRISM_REQUIRE(h_del.active_relay_coverage_pct == 0.0);
    PRISM_REQUIRE(h_del.profiles.empty());
    PRISM_REQUIRE(IsValidStrictJson(prismd::FleetProxyHealthToJson(h_del)));
    orphan_relays.StopAll();
  }

  // 3. Populated store + active relays + special characters in profile names.
  {
    prismd::ProfileStore store(tmp.path() / "populated_health");
    const auto p_http = store.CreateProfile(
        "Node \"Alpha\"\\EU\x01\t", "windows-11-rtx3060", "chromium");
    const auto p_socks = store.CreateProfile(
        "Node \"Beta\"\\AP\x1f", "macos-14-m2", "gecko");
    const auto p_direct = store.CreateProfile(
        "Direct \"Gamma\"\\US", "linux-ubuntu-mesa", "chromium");
    const auto p_del = store.CreateProfile(
        "Deleted", "windows-11-rtx3060", "chromium");
    PRISM_REQUIRE(store.DeleteProfile(p_del.id));
    (void)p_direct;

    prismd::ProxyRelayManager relays;
    PRISM_REQUIRE(relays
                      .StartRelay(prismd::ProxyRelayConfig{
                          p_http.id, "http", "127.0.0.1", 18211, "u1", "p1"})
                      .has_value());
    PRISM_REQUIRE(relays
                      .StartRelay(prismd::ProxyRelayConfig{
                          p_socks.id, "socks5", "127.0.0.1", 18212, "", ""})
                      .has_value());
    PRISM_REQUIRE(relays
                      .StartRelay(prismd::ProxyRelayConfig{
                          p_del.id, "http", "127.0.0.1", 18213, "", ""})
                      .has_value());

    const auto health = prismd::BuildFleetProxyHealth(store, relays);
    PRISM_REQUIRE(health.total_profiles == 3);
    PRISM_REQUIRE(health.profiles_with_proxy == 2);
    PRISM_REQUIRE(health.profiles_with_active_relay == 2);
    PRISM_REQUIRE(health.profiles_with_inactive_relay == 0);
    PRISM_REQUIRE(health.direct_profiles == 1);
    PRISM_REQUIRE(std::fabs(health.active_relay_coverage_pct - 66.6666667) <
                  0.01);
    PRISM_REQUIRE(health.profiles.size() == 3);
    PRISM_REQUIRE(health.profiles[0].profile_id <=
                  health.profiles[1].profile_id);
    PRISM_REQUIRE(health.profiles[1].profile_id <=
                  health.profiles[2].profile_id);

    const std::string json = prismd::FleetProxyHealthToJson(health);
    PRISM_REQUIRE(IsValidStrictJson(json));
    PRISM_REQUIRE(!HasRawControlCharOrDel(json));
    PRISM_REQUIRE(!ContainsNaNOrInfToken(json));
    PRISM_REQUIRE(json.find("\"active_relay_coverage_pct\":66.67") !=
                  std::string::npos);
    PRISM_REQUIRE(json.find("\\\"Alpha\\\"\\\\EU") != std::string::npos);
    relays.StopAll();
  }

  // 4. Direct FleetProxyHealthToJson strict escaping (quotes, backslashes, <0x20, NUL, DEL)
  //    and boundary/extreme values (NaN, +/-Inf, -0.0, tiny negatives, max size_t).
  {
    const std::size_t kMaxSize = std::numeric_limits<std::size_t>::max();
    const std::string kMaxSizeStr = std::to_string(kMaxSize);

    std::string adv_id("id-\"q\"\\s\b\f\n\r\t\x01\x1f\x7f");
    adv_id.push_back('\0');
    adv_id.append("end");

    const std::vector<double> zero_sanitized_vals = {
        std::numeric_limits<double>::quiet_NaN(),
        std::numeric_limits<double>::infinity(),
        -std::numeric_limits<double>::infinity(),
        -0.0,
        -0.004,
        0.004,
    };

    for (const double pct : zero_sanitized_vals) {
      prismd::FleetProxyHealth h{};
      h.total_profiles = kMaxSize;
      h.profiles_with_proxy = kMaxSize;
      h.profiles_with_active_relay = kMaxSize;
      h.profiles_with_inactive_relay = 0;
      h.direct_profiles = 0;
      h.active_relay_coverage_pct = pct;
      h.profiles.push_back(prismd::ProfileProxyHealthEntry{
          adv_id, "name\"\\\x02\x0b\x1e", true, false, "inactive\"\\\x07"});

      const std::string json = prismd::FleetProxyHealthToJson(h);
      PRISM_REQUIRE(IsValidStrictJson(json));
      PRISM_REQUIRE(!HasRawControlCharOrDel(json));
      PRISM_REQUIRE(!ContainsNaNOrInfToken(json));
      PRISM_REQUIRE(json.find("-0.00") == std::string::npos);
      PRISM_REQUIRE(json.find("\"active_relay_coverage_pct\":0.00") !=
                    std::string::npos);
      PRISM_REQUIRE(json.find("\"total_profiles\":" + kMaxSizeStr) !=
                    std::string::npos);
      PRISM_REQUIRE(
          json.find("id-\\\"q\\\"\\\\s\\b\\f\\n\\r\\t\\u0001\\u001f\\u007f"
                    "\\u0000end") != std::string::npos);
      PRISM_REQUIRE(json.find("name\\\"\\\\\\u0002\\u000b\\u001e") !=
                    std::string::npos);
      PRISM_REQUIRE(json.find("inactive\\\"\\\\\\u0007") != std::string::npos);
    }

    prismd::FleetProxyHealth extreme_pos{};
    extreme_pos.active_relay_coverage_pct = 1000000.75;
    const std::string j_pos = prismd::FleetProxyHealthToJson(extreme_pos);
    PRISM_REQUIRE(IsValidStrictJson(j_pos));
    PRISM_REQUIRE(!ContainsNaNOrInfToken(j_pos));
    PRISM_REQUIRE(j_pos.find("\"active_relay_coverage_pct\":100.00") !=
                  std::string::npos);

    prismd::FleetProxyHealth extreme_neg{};
    extreme_neg.active_relay_coverage_pct = -1000000.75;
    const std::string j_neg = prismd::FleetProxyHealthToJson(extreme_neg);
    PRISM_REQUIRE(IsValidStrictJson(j_neg));
    PRISM_REQUIRE(!ContainsNaNOrInfToken(j_neg));
    PRISM_REQUIRE(j_neg.find("\"active_relay_coverage_pct\":0.00") !=
                  std::string::npos);
  }
}

void TestProxyCoverageAuditEdgeCases() {
  ScopedTempDir tmp("prismd_proxy_audit_edge");

  // 1. Empty store & empty relay pool (zero-division safety, valid JSON, no NaN/Inf).
  {
    prismd::ProfileStore empty_store(tmp.path() / "empty_store");
    prismd::ProxyRelayManager empty_relays;

    const auto a1 = prismd::AuditProxyCoverage(empty_store, empty_relays);
    const auto a2 = prismd::AuditProxyCoverage(empty_store, empty_relays);
    PRISM_REQUIRE(a1.total_active_profiles == 0);
    PRISM_REQUIRE(a1.proxied_profiles == 0);
    PRISM_REQUIRE(a1.direct_profiles == 0);
    PRISM_REQUIRE(std::isfinite(a1.coverage_pct));
    PRISM_REQUIRE(a1.coverage_pct == 100.0);
    PRISM_REQUIRE(a1.authenticated_relays == 0);
    PRISM_REQUIRE(a1.unauthenticated_relays == 0);
    PRISM_REQUIRE(a1.unprotected_profile_ids.empty());

    const std::string j1 = prismd::ProxyCoverageAuditToJson(a1);
    const std::string j2 = prismd::ProxyCoverageAuditToJson(a2);
    PRISM_REQUIRE(j1 == j2);
    PRISM_REQUIRE(IsValidStrictJson(j1));
    PRISM_REQUIRE(!HasRawControlCharLt0x20(j1));
    PRISM_REQUIRE(!ContainsNaNOrInfToken(j1));
    PRISM_REQUIRE(j1.find("\"coverage_pct\":100.00") != std::string::npos);
    PRISM_REQUIRE(j1.find("\"unprotected_profile_ids\":[]") !=
                  std::string::npos);
  }

  // 2. Empty/all-deleted store with relays, and populated store with empty relay pool.
  {
    prismd::ProfileStore del_store(tmp.path() / "deleted_only");
    const auto d = del_store.CreateProfile("Del", "macos-14-m2", "gecko");
    PRISM_REQUIRE(del_store.DeleteProfile(d.id));

    prismd::ProxyRelayManager relays;
    PRISM_REQUIRE(relays
                      .StartRelay(prismd::ProxyRelayConfig{
                          d.id, "http", "127.0.0.1", 18221, "user", "pass"})
                      .has_value());
    PRISM_REQUIRE(relays
                      .StartRelay(prismd::ProxyRelayConfig{
                          "orphan-unauth", "socks5", "127.0.0.1", 18222, "", ""})
                      .has_value());

    const auto a_del = prismd::AuditProxyCoverage(del_store, relays);
    PRISM_REQUIRE(a_del.total_active_profiles == 0);
    PRISM_REQUIRE(a_del.proxied_profiles == 0);
    PRISM_REQUIRE(a_del.direct_profiles == 0);
    PRISM_REQUIRE(a_del.coverage_pct == 100.0);
    PRISM_REQUIRE(a_del.authenticated_relays == 1);
    PRISM_REQUIRE(a_del.unauthenticated_relays == 1);
    PRISM_REQUIRE(a_del.unprotected_profile_ids.empty());
    PRISM_REQUIRE(IsValidStrictJson(prismd::ProxyCoverageAuditToJson(a_del)));
    relays.StopAll();

    prismd::ProfileStore pop_store(tmp.path() / "populated_no_relays");
    const auto p1 =
        pop_store.CreateProfile("One", "windows-11-rtx3060", "chromium");
    const auto p2 =
        pop_store.CreateProfile("Two", "linux-ubuntu-mesa", "chromium");
    prismd::ProxyRelayManager empty_relays;

    const auto a_none = prismd::AuditProxyCoverage(pop_store, empty_relays);
    PRISM_REQUIRE(a_none.total_active_profiles == 2);
    PRISM_REQUIRE(a_none.proxied_profiles == 0);
    PRISM_REQUIRE(a_none.direct_profiles == 2);
    PRISM_REQUIRE(a_none.coverage_pct == 0.0);
    PRISM_REQUIRE(a_none.unprotected_profile_ids.size() == 2);
    PRISM_REQUIRE(a_none.unprotected_profile_ids[0] <=
                  a_none.unprotected_profile_ids[1]);
    PRISM_REQUIRE((a_none.unprotected_profile_ids[0] == p1.id ||
                   a_none.unprotected_profile_ids[1] == p1.id));
    PRISM_REQUIRE((a_none.unprotected_profile_ids[0] == p2.id ||
                   a_none.unprotected_profile_ids[1] == p2.id));
    const std::string j_none = prismd::ProxyCoverageAuditToJson(a_none);
    PRISM_REQUIRE(IsValidStrictJson(j_none));
    PRISM_REQUIRE(j_none.find("\"coverage_pct\":0.00") != std::string::npos);
  }

  // 3. Populated store with mixed authenticated/unauthenticated relays & direct profiles.
  {
    prismd::ProfileStore store(tmp.path() / "mixed_audit");
    const auto p1 = store.CreateProfile("P1", "windows-11-rtx3060", "chromium");
    const auto p2 = store.CreateProfile("P2", "macos-14-m2", "gecko");
    const auto p3 = store.CreateProfile("P3", "linux-ubuntu-mesa", "chromium");
    const auto p4 = store.CreateProfile("P4", "windows-11-rtx3060", "chromium");
    const auto p_del = store.CreateProfile("PDel", "macos-14-m2", "gecko");
    PRISM_REQUIRE(store.DeleteProfile(p_del.id));

    prismd::ProxyRelayManager relays;
    PRISM_REQUIRE(relays
                      .StartRelay(prismd::ProxyRelayConfig{
                          p1.id, "http", "127.0.0.1", 18231, "u1", "p1"})
                      .has_value());
    PRISM_REQUIRE(relays
                      .StartRelay(prismd::ProxyRelayConfig{
                          p2.id, "socks5", "127.0.0.1", 18232, "", ""})
                      .has_value());
    (void)p3;
    (void)p4;

    const auto audit = prismd::AuditProxyCoverage(store, relays);
    PRISM_REQUIRE(audit.total_active_profiles == 4);
    PRISM_REQUIRE(audit.proxied_profiles == 2);
    PRISM_REQUIRE(audit.direct_profiles == 2);
    PRISM_REQUIRE(audit.coverage_pct == 50.0);
    PRISM_REQUIRE(audit.authenticated_relays == 1);
    PRISM_REQUIRE(audit.unauthenticated_relays == 1);
    PRISM_REQUIRE(audit.unprotected_profile_ids.size() == 2);
    PRISM_REQUIRE(audit.unprotected_profile_ids[0] <=
                  audit.unprotected_profile_ids[1]);

    const std::string json = prismd::ProxyCoverageAuditToJson(audit);
    PRISM_REQUIRE(IsValidStrictJson(json));
    PRISM_REQUIRE(!HasRawControlCharLt0x20(json));
    PRISM_REQUIRE(!ContainsNaNOrInfToken(json));
    PRISM_REQUIRE(json.find("\"coverage_pct\":50.00") != std::string::npos);
    relays.StopAll();
  }

  // 4. Direct ProxyCoverageAuditToJson strict escaping (quotes, backslashes, <0x20, NUL)
  //    and boundary/extreme counts & non-finite coverage values.
  {
    const std::size_t kMaxSize = std::numeric_limits<std::size_t>::max();
    const std::string kMaxSizeStr = std::to_string(kMaxSize);

    std::string special_id("prof-\"q\"\\b\b\f\n\r\t\x01\x1f\x7f");
    special_id.push_back('\0');
    special_id.append("tail");

    const std::vector<double> non_finite_or_zero = {
        std::numeric_limits<double>::quiet_NaN(),
        std::numeric_limits<double>::infinity(),
        -std::numeric_limits<double>::infinity(),
        -0.0,
        -0.004,
        0.004,
        -1000000.75,
    };

    for (const double val : non_finite_or_zero) {
      prismd::ProxyCoverageAudit adv{};
      adv.total_active_profiles = kMaxSize;
      adv.proxied_profiles = kMaxSize;
      adv.direct_profiles = 0;
      adv.coverage_pct = val;
      adv.authenticated_relays = kMaxSize;
      adv.unauthenticated_relays = kMaxSize;
      adv.unprotected_profile_ids.push_back(special_id);
      adv.unprotected_profile_ids.push_back("ctrl-\x07\x0b\x1e\"\\");

      const std::string json = prismd::ProxyCoverageAuditToJson(adv);
      PRISM_REQUIRE(IsValidStrictJson(json));
      PRISM_REQUIRE(!HasRawControlCharOrDel(json));
      PRISM_REQUIRE(!ContainsNaNOrInfToken(json));
      PRISM_REQUIRE(json.find("-0.00") == std::string::npos);
      PRISM_REQUIRE(json.find("\"coverage_pct\":0.00") != std::string::npos);
      PRISM_REQUIRE(json.find("\"total_active_profiles\":" + kMaxSizeStr) !=
                    std::string::npos);
      PRISM_REQUIRE(
          json.find("prof-\\\"q\\\"\\\\b\\b\\f\\n\\r\\t\\u0001\\u001f\\u007f\\u0000"
                    "tail") != std::string::npos);
      PRISM_REQUIRE(json.find("ctrl-\\u0007\\u000b\\u001e\\\"\\\\") !=
                    std::string::npos);
    }

    prismd::ProxyCoverageAudit extreme_pos{};
    extreme_pos.coverage_pct = 1000000.75;
    const std::string j_pos = prismd::ProxyCoverageAuditToJson(extreme_pos);
    PRISM_REQUIRE(IsValidStrictJson(j_pos));
    PRISM_REQUIRE(!ContainsNaNOrInfToken(j_pos));
    PRISM_REQUIRE(j_pos.find("\"coverage_pct\":100.00") != std::string::npos);
  }
}

void TestAuditExportNdjsonEdgeCases() {
  ScopedTempDir tmp("prismd_audit_export_edge");
  const std::string kEmptySha256 = prismd::Sha256Hex("");
  PRISM_REQUIRE(kEmptySha256.size() == 64);

  // 1. Empty audit ledger & zero-limit boundary.
  {
    prismd::AuditLedger empty_ledger(tmp.path() / "empty_export_ledger");

    const auto r1 = prismd::ExportAuditNdjson(empty_ledger);
    const auto r2 = prismd::ExportAuditNdjson(empty_ledger, 0);
    const auto r3 = prismd::ExportAuditNdjson(
        empty_ledger, std::numeric_limits<std::size_t>::max());

    for (const auto& r : {r1, r2, r3}) {
      PRISM_REQUIRE(r.entry_count == 0);
      PRISM_REQUIRE(r.chain_valid);
      PRISM_REQUIRE(r.ndjson.empty());
      PRISM_REQUIRE(r.sha256 == kEmptySha256);
    }
  }

  // 2. Populated ledger with special characters (quotes, backslashes, control chars <0x20, DEL, NUL)
  //    and limit boundaries (0, 1, exact count, kMaxAuditExportEntries, size_t::max).
  const auto ledger_dir = tmp.path() / "populated_export_ledger";
  {
    prismd::AuditLedger ledger(ledger_dir);
    (void)ledger.Append("profile.create", "actor=ops;id=p1");

    std::string special_event("evt\"q\\s\b\f\n\r\t\x01\x1f\x7f");
    std::string special_detail("det\"q\\s\b\f\n\r\t\x02\x0b\x1e\x7f");
    special_detail.push_back('\0');
    special_detail.append("after_nul");
    (void)ledger.Append(special_event, special_detail);

    // Multi-byte UTF-8 boundary clamp test: 4094 ASCII bytes + 3-byte UTF-8 '€' (bytes 4094..4096)
    // crosses kMaxAuditFieldBytes (4096), verifying ClampUtf8Safe never splits UTF-8 code points.
    std::string long_utf8_detail(prismd::kMaxAuditFieldBytes - 2, 'x');
    long_utf8_detail.append("\xE2\x82\xAC");  // U+20AC EURO SIGN (3 bytes)
    long_utf8_detail.append("\xF0\x9F\x94\x92");  // 4-byte UTF-8 sequence
    long_utf8_detail.append(64, 'y');
    (void)ledger.Append("audit.long_utf8", long_utf8_detail);

    // Limit = 0 returns empty NDJSON with valid chain status and SHA-256 of "".
    const auto r_zero = prismd::ExportAuditNdjson(ledger, 0);
    PRISM_REQUIRE(r_zero.entry_count == 0);
    PRISM_REQUIRE(r_zero.chain_valid);
    PRISM_REQUIRE(r_zero.ndjson.empty());
    PRISM_REQUIRE(r_zero.sha256 == kEmptySha256);

    // Limit = 1 returns only the most recent entry.
    const auto r_one = prismd::ExportAuditNdjson(ledger, 1);
    PRISM_REQUIRE(r_one.entry_count == 1);
    PRISM_REQUIRE(r_one.chain_valid);
    PRISM_REQUIRE(r_one.sha256 == prismd::Sha256Hex(r_one.ndjson));
    const auto one_lines = SplitLines(r_one.ndjson);
    PRISM_REQUIRE(one_lines.size() == 1);
    PRISM_REQUIRE(IsValidStrictJson(one_lines[0]));
    PRISM_REQUIRE(IsValidUtf8(one_lines[0]));
    PRISM_REQUIRE(!HasRawControlCharOrDel(one_lines[0]));
    PRISM_REQUIRE(one_lines[0].find("audit.long_utf8") != std::string::npos);

    // Extreme limits (kMaxAuditExportEntries and size_t::max) clamp safely.
    const auto r_all = prismd::ExportAuditNdjson(ledger, 500);
    const auto r_cap =
        prismd::ExportAuditNdjson(ledger, prismd::kMaxAuditExportEntries);
    const auto r_max = prismd::ExportAuditNdjson(
        ledger, std::numeric_limits<std::size_t>::max());
    PRISM_REQUIRE(r_all.entry_count == 3);
    PRISM_REQUIRE(r_all.chain_valid);
    PRISM_REQUIRE(r_all.ndjson == r_cap.ndjson);
    PRISM_REQUIRE(r_all.ndjson == r_max.ndjson);
    PRISM_REQUIRE(r_all.sha256 == r_max.sha256);
    PRISM_REQUIRE(r_all.sha256 == prismd::Sha256Hex(r_all.ndjson));
    PRISM_REQUIRE(!ContainsNaNOrInfToken(r_all.ndjson));

    const auto lines = SplitLines(r_all.ndjson);
    PRISM_REQUIRE(lines.size() == 3);
    for (const auto line : lines) {
      PRISM_REQUIRE(IsValidStrictJson(line));
      PRISM_REQUIRE(IsValidUtf8(line));
      PRISM_REQUIRE(!HasRawControlCharOrDel(line));
    }
    // Second line must contain escaped quotes and backslashes.
    PRISM_REQUIRE(lines[1].find("evt\\\"q\\\\s") != std::string::npos);
    PRISM_REQUIRE(lines[1].find("det\\\"q\\\\s") != std::string::npos);
  }

  // 3. Tampered ledger on disk sets chain_valid == false while exporting valid NDJSON.
  {
    bool tampered = false;
    for (const auto& entry : std::filesystem::directory_iterator(ledger_dir)) {
      if (entry.is_regular_file()) {
        std::ifstream in(entry.path());
        std::ostringstream buf;
        buf << in.rdbuf();
        std::string content = buf.str();
        const std::size_t pos = content.find("actor=ops;id=p1");
        if (pos != std::string::npos) {
          content.replace(pos, 15, "actor=ops;id=p9");
          std::ofstream out(entry.path(), std::ios::trunc);
          out << content;
          tampered = true;
          break;
        }
      }
    }
    PRISM_REQUIRE(tampered);

    prismd::AuditLedger tampered_ledger(ledger_dir);
    const auto r_tampered = prismd::ExportAuditNdjson(tampered_ledger, 100);
    PRISM_REQUIRE(!r_tampered.chain_valid);
    PRISM_REQUIRE(r_tampered.entry_count == 3);
    PRISM_REQUIRE(r_tampered.sha256 == prismd::Sha256Hex(r_tampered.ndjson));
    const auto lines = SplitLines(r_tampered.ndjson);
    PRISM_REQUIRE(lines.size() == 3);
    for (const auto line : lines) {
      PRISM_REQUIRE(IsValidStrictJson(line));
      PRISM_REQUIRE(!HasRawControlCharOrDel(line));
    }
  }
}

void TestFleetAuditDigestEdgeCases() {
  ScopedTempDir tmp("prismd_fleet_audit_digest_edge");

  // 1. Empty audit ledger & empty profile store (zero-division safety, valid JSON, no NaN/Inf).
  {
    prismd::AuditLedger empty_ledger(tmp.path() / "empty_ledger");
    prismd::ProfileStore empty_store(tmp.path() / "empty_store");

    const auto d1 = prismd::BuildFleetAuditDigest(empty_ledger, empty_store);
    const auto d2 = prismd::BuildFleetAuditDigest(empty_ledger, empty_store);
    PRISM_REQUIRE(d1.total_events == 0);
    PRISM_REQUIRE(d1.chain_valid);
    PRISM_REQUIRE(d1.latest_hash.empty());
    PRISM_REQUIRE(d1.unique_actions == 0);
    PRISM_REQUIRE(d1.unique_profiles_referenced == 0);
    PRISM_REQUIRE(std::isfinite(d1.events_per_profile_avg));
    PRISM_REQUIRE(d1.events_per_profile_avg == 0.0);

    const std::string j1 = prismd::FleetAuditDigestToJson(d1);
    const std::string j2 = prismd::FleetAuditDigestToJson(d2);
    PRISM_REQUIRE(j1 == j2);
    PRISM_REQUIRE(IsValidStrictJson(j1));
    PRISM_REQUIRE(!HasRawControlCharOrDel(j1));
    PRISM_REQUIRE(!ContainsNaNOrInfToken(j1));
    PRISM_REQUIRE(j1.find("\"total_events\":0") != std::string::npos);
    PRISM_REQUIRE(j1.find("\"chain_valid\":true") != std::string::npos);
    PRISM_REQUIRE(j1.find("\"latest_hash\":\"\"") != std::string::npos);
    PRISM_REQUIRE(j1.find("\"events_per_profile_avg\":0.00") !=
                  std::string::npos);
  }

  // 2. Populated ledger with empty profile store:
  //    (a) no referenced profiles -> zero-division guarded to 0.0
  //    (b) explicit profile_id= tokens -> divides by unique_profiles_referenced.
  {
    prismd::ProfileStore empty_store(tmp.path() / "empty_store_2");

    prismd::AuditLedger no_ref_ledger(tmp.path() / "no_ref_ledger");
    (void)no_ref_ledger.Append("daemon.start", "version=0.1.0");
    (void)no_ref_ledger.Append("   ", "whitespace_event_maps_to_unknown");
    const auto d_no_ref =
        prismd::BuildFleetAuditDigest(no_ref_ledger, empty_store);
    PRISM_REQUIRE(d_no_ref.total_events == 2);
    PRISM_REQUIRE(d_no_ref.chain_valid);
    PRISM_REQUIRE(!d_no_ref.latest_hash.empty());
    PRISM_REQUIRE(d_no_ref.unique_actions == 2);
    PRISM_REQUIRE(d_no_ref.unique_profiles_referenced == 0);
    PRISM_REQUIRE(std::isfinite(d_no_ref.events_per_profile_avg));
    PRISM_REQUIRE(d_no_ref.events_per_profile_avg == 0.0);
    const std::string j_no_ref = prismd::FleetAuditDigestToJson(d_no_ref);
    PRISM_REQUIRE(IsValidStrictJson(j_no_ref));
    PRISM_REQUIRE(!ContainsNaNOrInfToken(j_no_ref));

    prismd::AuditLedger ext_ref_ledger(tmp.path() / "ext_ref_ledger");
    (void)ext_ref_ledger.Append("profile.sync",
                                "profile_id=ext-a;notprofile_id=ignored");
    (void)ext_ref_ledger.Append("profile.sync", "k=1,profile_id=ext-b|ok");
    (void)ext_ref_ledger.Append("profile.sync", "profile_id= ;empty_ignored");
    const auto d_ext =
        prismd::BuildFleetAuditDigest(ext_ref_ledger, empty_store);
    PRISM_REQUIRE(d_ext.total_events == 3);
    PRISM_REQUIRE(d_ext.unique_actions == 1);
    PRISM_REQUIRE(d_ext.unique_profiles_referenced == 2);
    PRISM_REQUIRE(std::fabs(d_ext.events_per_profile_avg - 1.5) < 1e-9);
    const std::string j_ext = prismd::FleetAuditDigestToJson(d_ext);
    PRISM_REQUIRE(IsValidStrictJson(j_ext));
    PRISM_REQUIRE(j_ext.find("\"events_per_profile_avg\":1.50") !=
                  std::string::npos);
  }

  // 3. Populated store + populated ledger: boundary matching, arrow clone syntax,
  //    special characters, and disk tamper detection.
  const auto ledger_dir = tmp.path() / "populated_digest_ledger";
  {
    prismd::ProfileStore store(tmp.path() / "populated_digest_store");
    const auto p1 = store.CreateProfile("One", "windows-11-rtx3060", "chromium");
    const auto p2 = store.CreateProfile("Two", "macos-14-m2", "gecko");

    prismd::AuditLedger ledger(ledger_dir);
    (void)ledger.Append("profile.clone", p1.id + "->" + p2.id);
    (void)ledger.Append("relay.start",
                        "profile_id=" + p1.id + ";note=\"q\"\\s\x01\x1f");
    const auto last = ledger.Append("health.check", "ok=true");

    const auto digest = prismd::BuildFleetAuditDigest(ledger, store);
    PRISM_REQUIRE(digest.total_events == 3);
    PRISM_REQUIRE(digest.chain_valid);
    PRISM_REQUIRE(digest.latest_hash == last.hash);
    PRISM_REQUIRE(digest.unique_actions == 3);
    PRISM_REQUIRE(digest.unique_profiles_referenced == 2);
    PRISM_REQUIRE(std::fabs(digest.events_per_profile_avg - 1.5) < 1e-9);

    const std::string json = prismd::FleetAuditDigestToJson(digest);
    PRISM_REQUIRE(IsValidStrictJson(json));
    PRISM_REQUIRE(!HasRawControlCharOrDel(json));
    PRISM_REQUIRE(!ContainsNaNOrInfToken(json));
    PRISM_REQUIRE(json.find("\"chain_valid\":true") != std::string::npos);
    PRISM_REQUIRE(json.find("\"events_per_profile_avg\":1.50") !=
                  std::string::npos);
  }

  // Tamper the ledger file on disk and verify chain_valid == false.
  {
    bool tampered = false;
    for (const auto& entry : std::filesystem::directory_iterator(ledger_dir)) {
      if (entry.is_regular_file()) {
        std::ifstream in(entry.path());
        std::ostringstream buf;
        buf << in.rdbuf();
        std::string content = buf.str();
        const std::size_t pos = content.find("ok=true");
        if (pos != std::string::npos) {
          content.replace(pos, 7, "ok=nope");
          std::ofstream out(entry.path(), std::ios::trunc);
          out << content;
          tampered = true;
          break;
        }
      }
    }
    PRISM_REQUIRE(tampered);

    prismd::AuditLedger tampered_ledger(ledger_dir);
    prismd::ProfileStore store(tmp.path() / "populated_digest_store");
    const auto digest = prismd::BuildFleetAuditDigest(tampered_ledger, store);
    PRISM_REQUIRE(!digest.chain_valid);
    PRISM_REQUIRE(digest.total_events == 3);
    const std::string json = prismd::FleetAuditDigestToJson(digest);
    PRISM_REQUIRE(IsValidStrictJson(json));
    PRISM_REQUIRE(json.find("\"chain_valid\":false") != std::string::npos);
  }

  // 4. Direct FleetAuditDigestToJson strict escaping (quotes, backslashes, <0x20, NUL, DEL)
  //    and boundary/extreme counts & non-finite/negative-zero averages.
  {
    const std::size_t kMaxSize = std::numeric_limits<std::size_t>::max();
    const std::string kMaxSizeStr = std::to_string(kMaxSize);

    std::string adv_hash("hash-\"q\"\\s\b\f\n\r\t\x01\x1f\x7f");
    adv_hash.push_back('\0');
    adv_hash.append("end");

    const std::vector<double> zero_sanitized_avgs = {
        std::numeric_limits<double>::quiet_NaN(),
        std::numeric_limits<double>::infinity(),
        -std::numeric_limits<double>::infinity(),
        -0.0,
        -0.004,
        0.004,
    };

    for (const double avg : zero_sanitized_avgs) {
      prismd::FleetAuditDigest adv{};
      adv.total_events = kMaxSize;
      adv.chain_valid = false;
      adv.latest_hash = adv_hash;
      adv.unique_actions = kMaxSize;
      adv.unique_profiles_referenced = kMaxSize;
      adv.events_per_profile_avg = avg;

      const std::string json = prismd::FleetAuditDigestToJson(adv);
      PRISM_REQUIRE(IsValidStrictJson(json));
      PRISM_REQUIRE(!HasRawControlCharOrDel(json));
      PRISM_REQUIRE(!ContainsNaNOrInfToken(json));
      PRISM_REQUIRE(json.find("-0.00") == std::string::npos);
      PRISM_REQUIRE(json.find("\"events_per_profile_avg\":0.00") !=
                    std::string::npos);
      PRISM_REQUIRE(json.find("\"total_events\":" + kMaxSizeStr) !=
                    std::string::npos);
      PRISM_REQUIRE(
          json.find("hash-\\\"q\\\"\\\\s\\b\\f\\n\\r\\t\\u0001\\u001f\\u007f"
                    "\\u0000end") != std::string::npos);
    }

    prismd::FleetAuditDigest huge_avg{};
    huge_avg.events_per_profile_avg = 1000000.75;
    const std::string j_huge = prismd::FleetAuditDigestToJson(huge_avg);
    PRISM_REQUIRE(IsValidStrictJson(j_huge));
    PRISM_REQUIRE(!ContainsNaNOrInfToken(j_huge));
    PRISM_REQUIRE(j_huge.find("\"events_per_profile_avg\":1000000.75") !=
                  std::string::npos);
  }
}

}  // namespace

int main() {
  TestFleetProxyHealthEdgeCases();
  TestProxyCoverageAuditEdgeCases();
  TestAuditExportNdjsonEdgeCases();
  TestFleetAuditDigestEdgeCases();
  std::cout
      << R"({"suite":"prismd_proxy_health_audit_export_digest_edge_cases","status":"PASS"})"
      << '\n';
  return 0;
}
