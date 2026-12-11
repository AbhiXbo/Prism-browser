// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Edge-Case Unit Tests for RelayLatencySummary,
// ProxyProtocolSummary, AuditTimelineStats, and AuditActorSummary

#include "../src/audit/audit_actor_summary.h"
#include "../src/audit/audit_ledger.h"
#include "../src/audit/audit_timeline_stats.h"
#include "../src/profiles/profile_store.h"
#include "../src/network/proxy_protocol_summary.h"
#include "../src/network/proxy_relay.h"
#include "../src/network/relay_latency_summary.h"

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

void TestRelayLatencySummaryEdgeCases() {
  ScopedTempDir tmp("prismd_relay_latency_edge");

  // 1. Empty store & empty relay pool (zero-division safety, valid JSON, no NaN/Inf).
  {
    prismd::ProfileStore empty_store(tmp.path() / "empty_store");
    prismd::ProxyRelayManager empty_relays;

    const auto s1 = prismd::BuildRelayLatencySummary(empty_store, empty_relays);
    const auto s2 = prismd::BuildRelayLatencySummary(empty_store, empty_relays);
    PRISM_REQUIRE(s1.total_configured_relays == 0);
    PRISM_REQUIRE(s1.active_relays == 0);
    PRISM_REQUIRE(s1.inactive_relays == 0);
    PRISM_REQUIRE(s1.http_relays == 0);
    PRISM_REQUIRE(s1.socks5_relays == 0);
    PRISM_REQUIRE(std::isfinite(s1.ready_ratio_pct));
    PRISM_REQUIRE(s1.ready_ratio_pct == 0.0);
    PRISM_REQUIRE(s1.relays.empty());

    const std::string j1 = prismd::RelayLatencySummaryToJson(s1);
    const std::string j2 = prismd::RelayLatencySummaryToJson(s2);
    PRISM_REQUIRE(j1 == j2);
    PRISM_REQUIRE(IsValidStrictJson(j1));
    PRISM_REQUIRE(!HasRawControlCharOrDel(j1));
    PRISM_REQUIRE(!ContainsNaNOrInfToken(j1));
    PRISM_REQUIRE(j1.find("\"ready_ratio_pct\":0.00") != std::string::npos);
    PRISM_REQUIRE(j1.find("\"relays\":[]") != std::string::npos);
  }

  // 2. Populated store with empty relay pool, and empty store with orphaned relays.
  {
    prismd::ProfileStore store(tmp.path() / "profiles_no_relays");
    (void)store.CreateProfile("Alpha", "windows-11-rtx3060", "chromium");
    prismd::ProxyRelayManager empty_relays;

    const auto s_no_relays =
        prismd::BuildRelayLatencySummary(store, empty_relays);
    PRISM_REQUIRE(s_no_relays.total_configured_relays == 0);
    PRISM_REQUIRE(s_no_relays.ready_ratio_pct == 0.0);
    PRISM_REQUIRE(s_no_relays.relays.empty());
    PRISM_REQUIRE(
        IsValidStrictJson(prismd::RelayLatencySummaryToJson(s_no_relays)));

    prismd::ProfileStore empty_store(tmp.path() / "empty_store_with_relays");
    prismd::ProxyRelayManager orphan_relays;
    const auto r_orphan = orphan_relays.StartRelay(prismd::ProxyRelayConfig{
        "orphan-prof", "http", "127.0.0.1", 18101, "", ""});
    PRISM_REQUIRE(r_orphan.has_value());

    const auto s_orphans =
        prismd::BuildRelayLatencySummary(empty_store, orphan_relays);
    PRISM_REQUIRE(s_orphans.total_configured_relays == 0);
    PRISM_REQUIRE(s_orphans.active_relays == 0);
    PRISM_REQUIRE(s_orphans.ready_ratio_pct == 0.0);
    PRISM_REQUIRE(s_orphans.relays.empty());
    orphan_relays.StopAll();
  }

  // 3. Populated store + mixed HTTP/SOCKS5 relays + deleted profile + orphaned relay.
  {
    prismd::ProfileStore store(tmp.path() / "populated_store");
    const auto p_http =
        store.CreateProfile("HttpProf", "windows-11-rtx3060", "chromium");
    const auto p_socks =
        store.CreateProfile("SocksProf", "macos-14-m2", "gecko");
    const auto p_direct =
        store.CreateProfile("DirectProf", "linux-ubuntu-mesa", "chromium");
    const auto p_deleted =
        store.CreateProfile("DeletedProf", "windows-11-rtx3060", "chromium");
    PRISM_REQUIRE(store.DeleteProfile(p_deleted.id));
    (void)p_direct;

    prismd::ProxyRelayManager relays;
    PRISM_REQUIRE(relays
                      .StartRelay(prismd::ProxyRelayConfig{
                          p_http.id, "http", "127.0.0.1", 18111, "u1", "p1"})
                      .has_value());
    PRISM_REQUIRE(relays
                      .StartRelay(prismd::ProxyRelayConfig{
                          p_socks.id, "socks5", "127.0.0.1", 18112, "u2", "p2"})
                      .has_value());
    PRISM_REQUIRE(relays
                      .StartRelay(prismd::ProxyRelayConfig{
                          p_deleted.id, "http", "127.0.0.1", 18113, "", ""})
                      .has_value());
    PRISM_REQUIRE(relays
                      .StartRelay(prismd::ProxyRelayConfig{
                          "untracked-id", "socks5", "127.0.0.1", 18114, "", ""})
                      .has_value());

    const auto summary = prismd::BuildRelayLatencySummary(store, relays);
    PRISM_REQUIRE(summary.total_configured_relays == 2);
    PRISM_REQUIRE(summary.active_relays == 2);
    PRISM_REQUIRE(summary.inactive_relays == 0);
    PRISM_REQUIRE(summary.http_relays == 1);
    PRISM_REQUIRE(summary.socks5_relays == 1);
    PRISM_REQUIRE(summary.ready_ratio_pct == 100.0);
    PRISM_REQUIRE(summary.relays.size() == 2);
    PRISM_REQUIRE(summary.relays[0].profile_id <= summary.relays[1].profile_id);

    const std::string json = prismd::RelayLatencySummaryToJson(summary);
    PRISM_REQUIRE(IsValidStrictJson(json));
    PRISM_REQUIRE(!HasRawControlCharOrDel(json));
    PRISM_REQUIRE(!ContainsNaNOrInfToken(json));
    PRISM_REQUIRE(json.find("\"ready_ratio_pct\":100.00") !=
                  std::string::npos);
    relays.StopAll();
  }

  // 4. Special characters & strict JSON escaping (quotes, backslashes, control chars < 0x20, NUL, DEL).
  {
    prismd::RelayLatencySummary adv{};
    adv.total_configured_relays = 2;
    adv.active_relays = 1;
    adv.inactive_relays = 1;
    adv.http_relays = 1;
    adv.socks5_relays = 1;
    adv.ready_ratio_pct = 50.0;

    std::string nul_id("prof-\"q\"\\s\b\f\n\r\t\x01\x1f\x7f");
    nul_id.push_back('\0');
    nul_id.append("tail");

    adv.relays.push_back(prismd::RelayStatusItem{
        nul_id,
        "http\"\\\x02\x0b\x1e",
        true,
    });
    adv.relays.push_back(prismd::RelayStatusItem{
        "plain-id",
        "socks5",
        false,
    });

    const std::string json = prismd::RelayLatencySummaryToJson(adv);
    PRISM_REQUIRE(IsValidStrictJson(json));
    PRISM_REQUIRE(!HasRawControlCharOrDel(json));
    PRISM_REQUIRE(
        json.find("prof-\\\"q\\\"\\\\s\\b\\f\\n\\r\\t\\u0001\\u001f\\u007f"
                  "\\u0000tail") != std::string::npos);
    PRISM_REQUIRE(json.find("http\\\"\\\\\\u0002\\u000b\\u001e") !=
                  std::string::npos);
  }

  // 5. Boundary and extreme latency ratio & count values (NaN, +/-Inf, -0.0, tiny negatives, max size_t).
  {
    const std::size_t kMaxSize = std::numeric_limits<std::size_t>::max();
    const std::string kMaxSizeStr = std::to_string(kMaxSize);

    const std::vector<double> non_finite_or_zero_ratios = {
        std::numeric_limits<double>::quiet_NaN(),
        std::numeric_limits<double>::infinity(),
        -std::numeric_limits<double>::infinity(),
        -0.0,
        -0.004,
        0.004,
    };

    for (const double val : non_finite_or_zero_ratios) {
      prismd::RelayLatencySummary s{};
      s.total_configured_relays = kMaxSize;
      s.active_relays = kMaxSize;
      s.inactive_relays = 0;
      s.http_relays = kMaxSize;
      s.socks5_relays = kMaxSize;
      s.ready_ratio_pct = val;

      const std::string json = prismd::RelayLatencySummaryToJson(s);
      PRISM_REQUIRE(IsValidStrictJson(json));
      PRISM_REQUIRE(!HasRawControlCharOrDel(json));
      PRISM_REQUIRE(!ContainsNaNOrInfToken(json));
      PRISM_REQUIRE(json.find("-0.00") == std::string::npos);
      PRISM_REQUIRE(json.find("\"ready_ratio_pct\":0.00") !=
                    std::string::npos);
      PRISM_REQUIRE(json.find("\"total_configured_relays\":" + kMaxSizeStr) !=
                    std::string::npos);
    }

    prismd::RelayLatencySummary extreme_pos{};
    extreme_pos.ready_ratio_pct = 1000000.75;
    const std::string j_pos = prismd::RelayLatencySummaryToJson(extreme_pos);
    PRISM_REQUIRE(IsValidStrictJson(j_pos));
    PRISM_REQUIRE(!ContainsNaNOrInfToken(j_pos));
    PRISM_REQUIRE(j_pos.find("\"ready_ratio_pct\":100.00") !=
                  std::string::npos);

    prismd::RelayLatencySummary extreme_neg{};
    extreme_neg.ready_ratio_pct = -1000000.75;
    const std::string j_neg = prismd::RelayLatencySummaryToJson(extreme_neg);
    PRISM_REQUIRE(IsValidStrictJson(j_neg));
    PRISM_REQUIRE(!ContainsNaNOrInfToken(j_neg));
    PRISM_REQUIRE(j_neg.find("\"ready_ratio_pct\":0.00") !=
                  std::string::npos);
  }
}

void TestProxyProtocolSummaryEdgeCases() {
  ScopedTempDir tmp("prismd_proxy_proto_edge");

  // 1. Empty store & empty relay pool (zero-division safety, valid JSON, no NaN/Inf).
  {
    prismd::ProfileStore empty_store(tmp.path() / "empty_store");
    prismd::ProxyRelayManager empty_relays;

    const auto s1 = prismd::BuildProxyProtocolSummary(empty_store, empty_relays);
    const auto s2 = prismd::BuildProxyProtocolSummary(empty_store, empty_relays);
    PRISM_REQUIRE(s1.total_profiles == 0);
    PRISM_REQUIRE(s1.profiles_with_proxy == 0);
    PRISM_REQUIRE(s1.profiles_without_proxy == 0);
    PRISM_REQUIRE(s1.active_relays == 0);
    PRISM_REQUIRE(std::isfinite(s1.relay_coverage_pct));
    PRISM_REQUIRE(s1.relay_coverage_pct == 0.0);
    PRISM_REQUIRE(s1.by_protocol.empty());

    const std::string j1 = prismd::ProxyProtocolSummaryToJson(s1);
    const std::string j2 = prismd::ProxyProtocolSummaryToJson(s2);
    PRISM_REQUIRE(j1 == j2);
    PRISM_REQUIRE(IsValidStrictJson(j1));
    PRISM_REQUIRE(!HasRawControlCharOrDel(j1));
    PRISM_REQUIRE(!ContainsNaNOrInfToken(j1));
    PRISM_REQUIRE(j1.find("\"relay_coverage_pct\":0.00") != std::string::npos);
    PRISM_REQUIRE(j1.find("\"by_protocol\":[]") != std::string::npos);
  }

  // 2. Empty store or all-deleted store with active relays (zero profiles, non-zero relays).
  {
    prismd::ProfileStore deleted_only_store(tmp.path() / "deleted_only_store");
    const auto d1 = deleted_only_store.CreateProfile(
        "Gone", "windows-11-rtx3060", "chromium");
    PRISM_REQUIRE(deleted_only_store.DeleteProfile(d1.id));

    prismd::ProxyRelayManager relays;
    PRISM_REQUIRE(relays
                      .StartRelay(prismd::ProxyRelayConfig{
                          d1.id, "http", "127.0.0.1", 18121, "", ""})
                      .has_value());

    const auto s =
        prismd::BuildProxyProtocolSummary(deleted_only_store, relays);
    PRISM_REQUIRE(s.total_profiles == 0);
    PRISM_REQUIRE(s.profiles_with_proxy == 0);
    PRISM_REQUIRE(s.profiles_without_proxy == 0);
    PRISM_REQUIRE(s.active_relays == 1);
    PRISM_REQUIRE(s.relay_coverage_pct == 0.0);
    PRISM_REQUIRE(s.by_protocol.empty());

    const std::string json = prismd::ProxyProtocolSummaryToJson(s);
    PRISM_REQUIRE(IsValidStrictJson(json));
    PRISM_REQUIRE(!ContainsNaNOrInfToken(json));
    relays.StopAll();
  }

  // 3. Populated store + mixed relays + direct fallback + deterministic bucket ordering.
  {
    prismd::ProfileStore store(tmp.path() / "mixed_store");
    const auto p1 = store.CreateProfile("P1", "windows-11-rtx3060", "chromium");
    const auto p2 = store.CreateProfile("P2", "windows-11-rtx3060", "chromium");
    const auto p3 = store.CreateProfile("P3", "macos-14-m2", "gecko");
    const auto p4 = store.CreateProfile("P4", "linux-ubuntu-mesa", "chromium");
    const auto p_del = store.CreateProfile("PDel", "macos-14-m2", "gecko");
    PRISM_REQUIRE(store.DeleteProfile(p_del.id));
    (void)p4;

    prismd::ProxyRelayManager relays;
    PRISM_REQUIRE(relays
                      .StartRelay(prismd::ProxyRelayConfig{
                          p1.id, "http", "127.0.0.1", 18131, "", ""})
                      .has_value());
    PRISM_REQUIRE(relays
                      .StartRelay(prismd::ProxyRelayConfig{
                          p2.id, "http", "127.0.0.1", 18132, "", ""})
                      .has_value());
    PRISM_REQUIRE(relays
                      .StartRelay(prismd::ProxyRelayConfig{
                          p3.id, "socks5", "127.0.0.1", 18133, "", ""})
                      .has_value());

    const auto s = prismd::BuildProxyProtocolSummary(store, relays);
    PRISM_REQUIRE(s.total_profiles == 4);
    PRISM_REQUIRE(s.profiles_with_proxy == 3);
    PRISM_REQUIRE(s.profiles_without_proxy == 1);
    PRISM_REQUIRE(s.active_relays == 3);
    PRISM_REQUIRE(s.relay_coverage_pct == 75.0);
    PRISM_REQUIRE(s.by_protocol.size() == 3);
    // Count desc, then protocol asc: http(2), direct(1), socks5(1).
    PRISM_REQUIRE(s.by_protocol[0].protocol == "http");
    PRISM_REQUIRE(s.by_protocol[0].count == 2);
    PRISM_REQUIRE(s.by_protocol[0].percentage == 50.0);
    PRISM_REQUIRE(s.by_protocol[1].protocol == "direct");
    PRISM_REQUIRE(s.by_protocol[1].count == 1);
    PRISM_REQUIRE(s.by_protocol[1].percentage == 25.0);
    PRISM_REQUIRE(s.by_protocol[2].protocol == "socks5");
    PRISM_REQUIRE(s.by_protocol[2].count == 1);
    PRISM_REQUIRE(s.by_protocol[2].percentage == 25.0);

    const std::string json = prismd::ProxyProtocolSummaryToJson(s);
    PRISM_REQUIRE(IsValidStrictJson(json));
    PRISM_REQUIRE(!HasRawControlCharOrDel(json));
    PRISM_REQUIRE(!ContainsNaNOrInfToken(json));
    PRISM_REQUIRE(json.find("\"relay_coverage_pct\":75.00") !=
                  std::string::npos);
    relays.StopAll();
  }

  // 4. Special characters & strict JSON escaping + boundary/extreme percentages and counts.
  {
    const std::size_t kMaxSize = std::numeric_limits<std::size_t>::max();
    prismd::ProxyProtocolSummary adv{};
    adv.total_profiles = kMaxSize;
    adv.profiles_with_proxy = kMaxSize;
    adv.profiles_without_proxy = 0;
    adv.active_relays = kMaxSize;
    adv.relay_coverage_pct = std::numeric_limits<double>::quiet_NaN();

    std::string special_proto("proto-\"q\"\\b\b\f\n\r\t\x01\x1f\x7f");
    special_proto.push_back('\0');
    special_proto.append("z");

    adv.by_protocol.push_back(prismd::ProxyProtocolBucket{
        special_proto, kMaxSize, std::numeric_limits<double>::infinity()});
    adv.by_protocol.push_back(prismd::ProxyProtocolBucket{
        "neg-limit", 1, -std::numeric_limits<double>::infinity()});
    adv.by_protocol.push_back(
        prismd::ProxyProtocolBucket{"over-100", 2, 1e300});
    adv.by_protocol.push_back(
        prismd::ProxyProtocolBucket{"under-0", 3, -55.5});
    adv.by_protocol.push_back(
        prismd::ProxyProtocolBucket{"neg-zero", 4, -0.0});

    const std::string json = prismd::ProxyProtocolSummaryToJson(adv);
    PRISM_REQUIRE(IsValidStrictJson(json));
    PRISM_REQUIRE(!HasRawControlCharOrDel(json));
    PRISM_REQUIRE(!ContainsNaNOrInfToken(json));
    PRISM_REQUIRE(json.find("-0.00") == std::string::npos);
    PRISM_REQUIRE(json.find("\"relay_coverage_pct\":0.00") !=
                  std::string::npos);
    PRISM_REQUIRE(
        json.find("proto-\\\"q\\\"\\\\b\\b\\f\\n\\r\\t\\u0001\\u001f\\u007f"
                  "\\u0000z") != std::string::npos);
    PRISM_REQUIRE(json.find("\"protocol\":\"over-100\",\"count\":2,"
                            "\"percentage\":100.00") != std::string::npos);
    PRISM_REQUIRE(json.find("\"protocol\":\"under-0\",\"count\":3,"
                            "\"percentage\":0.00") != std::string::npos);
    PRISM_REQUIRE(json.find("\"total_profiles\":" + std::to_string(kMaxSize)) !=
                  std::string::npos);
  }
}

void TestAuditTimelineStatsEdgeCases() {
  ScopedTempDir tmp("prismd_audit_timeline_edge");

  // 1. Empty audit ledger.
  {
    prismd::AuditLedger empty_ledger(tmp.path() / "empty_ledger");
    const auto s1 = prismd::ComputeAuditTimelineStats(empty_ledger);
    const auto s2 = prismd::ComputeAuditTimelineStats(empty_ledger);
    PRISM_REQUIRE(s1.total_entries == 0);
    PRISM_REQUIRE(s1.chain_valid);
    PRISM_REQUIRE(s1.distinct_days == 0);
    PRISM_REQUIRE(s1.distinct_event_types == 0);
    PRISM_REQUIRE(s1.most_frequent_event.empty());
    PRISM_REQUIRE(s1.by_day.empty());
    PRISM_REQUIRE(s1.by_event_type.empty());

    const std::string j1 = prismd::AuditTimelineStatsToJson(s1);
    const std::string j2 = prismd::AuditTimelineStatsToJson(s2);
    PRISM_REQUIRE(j1 == j2);
    PRISM_REQUIRE(IsValidStrictJson(j1));
    PRISM_REQUIRE(!HasRawControlCharOrDel(j1));
    PRISM_REQUIRE(!ContainsNaNOrInfToken(j1));
    PRISM_REQUIRE(j1.find("\"total_entries\":0") != std::string::npos);
    PRISM_REQUIRE(j1.find("\"chain_valid\":true") != std::string::npos);
    PRISM_REQUIRE(j1.find("\"by_day\":{}") != std::string::npos);
    PRISM_REQUIRE(j1.find("\"by_event_type\":{}") != std::string::npos);
  }

  // 2. Populated audit ledger: tie-breaking, empty event -> "unknown", special chars, tamper detection.
  const auto ledger_dir = tmp.path() / "populated_timeline_ledger";
  {
    prismd::AuditLedger ledger(ledger_dir);
    (void)ledger.Append("zeta.event", "actor=ops");
    (void)ledger.Append("zeta.event", "actor=ops");
    (void)ledger.Append("alpha.event", "actor=ops");
    (void)ledger.Append("alpha.event", "actor=ops");
    (void)ledger.Append("", "empty event");
    (void)ledger.Append("evt\"quoted\\slash\x01\t\n\x1f", "special=1");

    const auto stats = prismd::ComputeAuditTimelineStats(ledger);
    PRISM_REQUIRE(stats.total_entries == 6);
    PRISM_REQUIRE(stats.chain_valid);
    PRISM_REQUIRE(stats.distinct_days >= 1);
    PRISM_REQUIRE(stats.distinct_event_types == 4);
    // alpha.event and zeta.event tie at 2; lexicographically first wins.
    PRISM_REQUIRE(stats.most_frequent_event == "alpha.event");
    PRISM_REQUIRE(stats.by_event_type.at("alpha.event") == 2);
    PRISM_REQUIRE(stats.by_event_type.at("zeta.event") == 2);
    PRISM_REQUIRE(stats.by_event_type.at("unknown") == 1);

    const std::string json = prismd::AuditTimelineStatsToJson(stats);
    PRISM_REQUIRE(IsValidStrictJson(json));
    PRISM_REQUIRE(!HasRawControlCharOrDel(json));
    PRISM_REQUIRE(!ContainsNaNOrInfToken(json));
    PRISM_REQUIRE(json.find("evt\\\"quoted\\\\slash") != std::string::npos);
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
        const std::size_t pos = content.find("special=1");
        if (pos != std::string::npos) {
          content.replace(pos, 9, "special=9");
          std::ofstream out(entry.path(), std::ios::trunc);
          out << content;
          tampered = true;
          break;
        }
      }
    }
    PRISM_REQUIRE(tampered);

    prismd::AuditLedger tampered_ledger(ledger_dir);
    const auto stats = prismd::ComputeAuditTimelineStats(tampered_ledger);
    PRISM_REQUIRE(!stats.chain_valid);
    PRISM_REQUIRE(stats.total_entries == 6);
    const std::string json = prismd::AuditTimelineStatsToJson(stats);
    PRISM_REQUIRE(IsValidStrictJson(json));
    PRISM_REQUIRE(json.find("\"chain_valid\":false") != std::string::npos);
  }

  // 3. Direct AuditTimelineStatsToJson escaping of all control chars < 0x20, DEL, NUL, and extreme counts.
  {
    const std::size_t kMaxSize = std::numeric_limits<std::size_t>::max();
    prismd::AuditTimelineStats adv{};
    adv.total_entries = kMaxSize;
    adv.chain_valid = false;
    adv.distinct_days = kMaxSize;
    adv.distinct_event_types = kMaxSize;

    std::string tricky("ev\"\\_\b\f\n\r\t\x01\x1f\x7f");
    tricky.push_back('\0');
    tricky.append("end");

    adv.most_frequent_event = tricky;
    adv.by_day["2026-12-09\"\t\\"] = kMaxSize;
    adv.by_event_type[tricky] = kMaxSize;

    const std::string json = prismd::AuditTimelineStatsToJson(adv);
    PRISM_REQUIRE(IsValidStrictJson(json));
    PRISM_REQUIRE(!HasRawControlCharOrDel(json));
    PRISM_REQUIRE(!ContainsNaNOrInfToken(json));
    PRISM_REQUIRE(
        json.find("ev\\\"\\\\_\\b\\f\\n\\r\\t\\u0001\\u001f\\u007f\\u0000end") !=
        std::string::npos);
    PRISM_REQUIRE(json.find("\"total_entries\":" + std::to_string(kMaxSize)) !=
                  std::string::npos);
  }
}

void TestAuditActorSummaryEdgeCases() {
  ScopedTempDir tmp("prismd_audit_actor_edge");

  // 1. Empty audit ledger (zero-division safety, valid JSON, no NaN/Inf).
  {
    prismd::AuditLedger empty_ledger(tmp.path() / "empty_actor_ledger");
    const auto s1 = prismd::BuildAuditActorSummary(empty_ledger);
    const auto s2 = prismd::BuildAuditActorSummary(empty_ledger);
    PRISM_REQUIRE(s1.total_events == 0);
    PRISM_REQUIRE(s1.unique_actors == 0);
    PRISM_REQUIRE(s1.unique_actions == 0);
    PRISM_REQUIRE(s1.by_actor.empty());
    PRISM_REQUIRE(s1.by_action.empty());

    const std::string j1 = prismd::AuditActorSummaryToJson(s1);
    const std::string j2 = prismd::AuditActorSummaryToJson(s2);
    PRISM_REQUIRE(j1 == j2);
    PRISM_REQUIRE(IsValidStrictJson(j1));
    PRISM_REQUIRE(!HasRawControlCharLt0x20(j1));
    PRISM_REQUIRE(!ContainsNaNOrInfToken(j1));
    PRISM_REQUIRE(j1.find("\"total_events\":0") != std::string::npos);
    PRISM_REQUIRE(j1.find("\"by_actor\":[]") != std::string::npos);
    PRISM_REQUIRE(j1.find("\"by_action\":[]") != std::string::npos);
  }

  // 2. Populated ledger: actor= token parsing, boundary checks, prefix fallback,
  //    unknown fallback, and special characters (quotes, backslashes, control chars).
  {
    prismd::AuditLedger ledger(tmp.path() / "populated_actor_ledger");
    (void)ledger.Append("profile.create", "actor=ops-admin;id=p1");
    (void)ledger.Append("profile.update", "k=1,actor=ops-admin|ok");
    (void)ledger.Append("relay.start", "notactor=fake actor=ci\"bot\\1");
    (void)ledger.Append("relay.stop", "actor= ;empty_actor_falls_back");
    (void)ledger.Append("standalone_evt", "detail=no_actor_no_dot");
    (void)ledger.Append("   ", "whitespace_event");

    const auto summary = prismd::BuildAuditActorSummary(ledger);
    PRISM_REQUIRE(summary.total_events == 6);
    PRISM_REQUIRE(summary.unique_actors == 4);
    PRISM_REQUIRE(summary.unique_actions == 6);

    // ops-admin (2), unknown (2), ci"bot\1 (1), relay (1)
    PRISM_REQUIRE(summary.by_actor.size() == 4);
    PRISM_REQUIRE(summary.by_actor[0].name == "ops-admin");
    PRISM_REQUIRE(summary.by_actor[0].count == 2);
    PRISM_REQUIRE(summary.by_actor[1].name == "unknown");
    PRISM_REQUIRE(summary.by_actor[1].count == 2);
    PRISM_REQUIRE(summary.by_actor[2].name == "ci\"bot\\1");
    PRISM_REQUIRE(summary.by_actor[2].count == 1);
    PRISM_REQUIRE(summary.by_actor[3].name == "relay");
    PRISM_REQUIRE(summary.by_actor[3].count == 1);

    for (const auto& b : summary.by_actor) {
      PRISM_REQUIRE(std::isfinite(b.percentage));
      PRISM_REQUIRE(b.percentage > 0.0 && b.percentage <= 100.0);
    }

    const std::string json = prismd::AuditActorSummaryToJson(summary);
    PRISM_REQUIRE(IsValidStrictJson(json));
    PRISM_REQUIRE(!HasRawControlCharLt0x20(json));
    PRISM_REQUIRE(!ContainsNaNOrInfToken(json));
    PRISM_REQUIRE(json.find("ci\\\"bot\\\\1") != std::string::npos);
  }

  // 3. Direct AuditActorSummaryToJson: strict JSON escaping for control chars < 0x20,
  //    NUL bytes, quotes, backslashes, non-finite percentages, and extreme counts.
  {
    const std::size_t kMaxSize = std::numeric_limits<std::size_t>::max();
    prismd::AuditActorSummary adv{};
    adv.total_events = kMaxSize;
    adv.unique_actors = kMaxSize;
    adv.unique_actions = kMaxSize;

    std::string ctrl_name("act\"\\_\b\f\n\r\t\x01\x1f");
    ctrl_name.push_back('\0');
    ctrl_name.append("end");

    adv.by_actor.push_back(prismd::AuditActorBucket{
        ctrl_name, kMaxSize, std::numeric_limits<double>::quiet_NaN()});
    adv.by_actor.push_back(prismd::AuditActorBucket{
        "pos-limit", 1, std::numeric_limits<double>::infinity()});
    adv.by_actor.push_back(prismd::AuditActorBucket{
        "neg-limit", 2, -std::numeric_limits<double>::infinity()});
    adv.by_action.push_back(prismd::AuditActorBucket{
        "act\"\\extreme\x07\x10", kMaxSize, 1000000.25});

    const std::string json = prismd::AuditActorSummaryToJson(adv);
    PRISM_REQUIRE(IsValidStrictJson(json));
    PRISM_REQUIRE(!HasRawControlCharLt0x20(json));
    PRISM_REQUIRE(!ContainsNaNOrInfToken(json));
    PRISM_REQUIRE(
        json.find("act\\\"\\\\_\\b\\f\\n\\r\\t\\u0001\\u001f\\u0000end") !=
        std::string::npos);
    PRISM_REQUIRE(json.find("act\\\"\\\\extreme\\u0007\\u0010") !=
                  std::string::npos);
    PRISM_REQUIRE(json.find("\"percentage\":0.00") != std::string::npos);
    PRISM_REQUIRE(json.find("\"percentage\":100.00") != std::string::npos);
    PRISM_REQUIRE(json.find("\"total_events\":" + std::to_string(kMaxSize)) !=
                  std::string::npos);
  }
}

}  // namespace

int main() {
  TestRelayLatencySummaryEdgeCases();
  TestProxyProtocolSummaryEdgeCases();
  TestAuditTimelineStatsEdgeCases();
  TestAuditActorSummaryEdgeCases();
  std::cout
      << R"({"suite":"prismd_latency_protocol_timeline_actor_edge_cases","status":"PASS"})"
      << '\n';
  return 0;
}
