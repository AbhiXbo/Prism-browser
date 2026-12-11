// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#include "prism/ua/prism_ua_metadata.h"

#include <array>
#include <charconv>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace prism::ua {
namespace {

constexpr std::size_t kMaxVersionStringLength = 256;
constexpr std::size_t kMaxStructuredStringLength = 4096;
constexpr std::size_t kMaxListEntries = 64;
constexpr std::size_t kMaxLocaleInputLength = 256;
constexpr std::size_t kMaxOsFieldLength = 128;

constexpr std::array<std::string_view, 11> kGreaseChars = {
    " ", "(", ":", "-", ".", "/", ")", ";", "=", "?", "_",
};
constexpr std::array<std::string_view, 3> kGreaseVersions = {"8", "99", "24"};
constexpr std::array<std::array<std::size_t, 3>, 6> kOrders3 = {{
    {0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0},
}};
constexpr std::array<std::array<std::size_t, 2>, 2> kOrders2 = {{{0, 1}, {1, 0}}};

std::string ExtractMajorVersionString(std::string_view version) {
  const auto dot_pos = version.find('.');
  return std::string(dot_pos == std::string_view::npos ? version : version.substr(0, dot_pos));
}

std::string FormatGreaseVersion(std::string_view raw_version, BrandVersionType version_type) {
  const bool has_dot = raw_version.find('.') != std::string_view::npos;
  if (version_type == BrandVersionType::kMajorVersion) {
    return has_dot ? ExtractMajorVersionString(raw_version) : std::string(raw_version);
  }
  return has_dot ? std::string(raw_version) : (std::string(raw_version) + ".0.0.0");
}

constexpr bool IsAsciiAlpha(char ch) {
  return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z');
}

constexpr bool IsAsciiDigit(char ch) { return ch >= '0' && ch <= '9'; }

constexpr bool IsAsciiAlnum(char ch) { return IsAsciiAlpha(ch) || IsAsciiDigit(ch); }

constexpr char ToAsciiLower(char ch) {
  return (ch >= 'A' && ch <= 'Z') ? static_cast<char>(ch - 'A' + 'a') : ch;
}

constexpr char ToAsciiUpper(char ch) {
  return (ch >= 'a' && ch <= 'z') ? static_cast<char>(ch - 'a' + 'A') : ch;
}

std::string_view TrimAsciiWhitespace(std::string_view sv) {
  while (!sv.empty() && (sv.front() == ' ' || sv.front() == '\t')) sv.remove_prefix(1);
  while (!sv.empty() && (sv.back() == ' ' || sv.back() == '\t')) sv.remove_suffix(1);
  return sv;
}

bool AllAsciiAlpha(std::string_view sv) {
  for (const char ch : sv) {
    if (!IsAsciiAlpha(ch)) return false;
  }
  return !sv.empty();
}

bool AllAsciiDigit(std::string_view sv) {
  for (const char ch : sv) {
    if (!IsAsciiDigit(ch)) return false;
  }
  return !sv.empty();
}

bool AllAsciiAlnum(std::string_view sv) {
  for (const char ch : sv) {
    if (!IsAsciiAlnum(ch)) return false;
  }
  return !sv.empty();
}

}  // namespace

uint32_t ParseMajorVersion(std::string_view full_version) {
  if (full_version.empty() || full_version.size() > kMaxVersionStringLength) return 0;
  const auto dot_pos = full_version.find('.');
  const std::string_view major_sv = dot_pos == std::string_view::npos ? full_version : full_version.substr(0, dot_pos);
  if (major_sv.empty()) return 0;
  uint32_t value = 0;
  const auto [ptr, ec] = std::from_chars(major_sv.data(), major_sv.data() + major_sv.size(), value);
  return (ec == std::errc{} && ptr == major_sv.data() + major_sv.size()) ? value : 0;
}

BrandVersion GenerateGreaseBrandVersion(
    uint32_t seed, BrandVersionType version_type,
    const std::optional<std::string>& custom_grease_brand,
    const std::optional<std::string>& custom_grease_version) {
  std::string brand;
  if (custom_grease_brand.has_value() && !custom_grease_brand->empty()) {
    brand = *custom_grease_brand;
  } else {
    const std::size_t seed_idx = static_cast<std::size_t>(seed);
    brand = "Not" + std::string(kGreaseChars[seed_idx % kGreaseChars.size()]) + "A" +
            std::string(kGreaseChars[(seed_idx + 1U) % kGreaseChars.size()]) + "Brand";
  }
  std::string raw_ver = (custom_grease_version.has_value() && !custom_grease_version->empty())
                            ? *custom_grease_version
                            : std::string(kGreaseVersions[seed % kGreaseVersions.size()]);
  return BrandVersion{.brand = std::move(brand), .version = FormatGreaseVersion(raw_ver, version_type)};
}

BrandVersionList GenerateBrandVersionList(
    uint32_t seed, std::string_view chromium_version, std::string_view product_brand,
    std::string_view product_version, BrandVersionType version_type,
    const std::optional<std::string>& custom_grease_brand,
    const std::optional<std::string>& custom_grease_version) {
  BrandVersion grease_bv = GenerateGreaseBrandVersion(seed, version_type, custom_grease_brand, custom_grease_version);
  BrandVersion chromium_bv{.brand = "Chromium", .version = std::string(chromium_version)};
  if (product_brand.empty()) {
    const auto& order = kOrders2[seed % kOrders2.size()];
    BrandVersionList list(2);
    list[order[0]] = std::move(grease_bv);
    list[order[1]] = std::move(chromium_bv);
    return list;
  }
  BrandVersion product_bv{.brand = std::string(product_brand), .version = std::string(product_version)};
  const auto& order = kOrders3[seed % kOrders3.size()];
  BrandVersionList list(3);
  list[order[0]] = std::move(grease_bv);
  list[order[1]] = std::move(chromium_bv);
  list[order[2]] = std::move(product_bv);
  return list;
}

std::vector<std::string> ResolveFormFactors(const PrismProfileConfig& config) {
  if (!config.form_factors.empty()) return config.form_factors;
  return config.mobile ? std::vector<std::string>{"Mobile"} : std::vector<std::string>{"Desktop"};
}

UserAgentMetadata BuildUserAgentMetadata(const PrismProfileConfig& config, bool only_low_entropy_ch) {
  const uint32_t effective_major = config.major_version != 0 ? config.major_version : ParseMajorVersion(config.full_version);
  const std::string major_str = std::to_string(effective_major);
  const std::string effective_full = config.full_version.empty() ? (major_str + ".0.0.0") : config.full_version;
  const std::string prod_major = config.product_major_version.empty() ? major_str : config.product_major_version;
  const std::string prod_full = config.product_full_version.empty() ? effective_full : config.product_full_version;

  UserAgentMetadata m;
  m.brands = GenerateBrandVersionList(effective_major, major_str, config.product_brand, prod_major,
                                      BrandVersionType::kMajorVersion, config.custom_grease_brand,
                                      config.custom_grease_version);
  m.mobile = config.mobile;
  m.platform = config.platform;
  if (only_low_entropy_ch) return m;

  m.full_version_list = GenerateBrandVersionList(effective_major, effective_full, config.product_brand, prod_full,
                                                 BrandVersionType::kFullVersion, config.custom_grease_brand,
                                                 config.custom_grease_version);
  m.full_version = effective_full;
  m.platform_version = config.platform_version;
  m.architecture = config.architecture;
  m.bitness = config.bitness;
  m.model = config.model;
  m.wow64 = config.wow64;
  m.form_factors = ResolveFormFactors(config);
  return m;
}

std::string SerializeStructuredString(std::string_view value) {
  const std::string_view bounded =
      value.size() > kMaxStructuredStringLength ? value.substr(0, kMaxStructuredStringLength) : value;
  std::string out;
  out.reserve(bounded.size() + 2);
  out.push_back('"');
  for (const char raw_ch : bounded) {
    const auto ch = static_cast<unsigned char>(raw_ch);
    if (ch == '\\' || ch == '"') out.push_back('\\');
    if (ch >= 0x20 && ch <= 0x7E) out.push_back(static_cast<char>(ch));
  }
  out.push_back('"');
  return out;
}

std::string SerializeStructuredBoolean(bool value) { return value ? "?1" : "?0"; }

std::string SerializeBrandVersionList(const BrandVersionList& list) {
  std::string out;
  const std::size_t count = list.size() > kMaxListEntries ? kMaxListEntries : list.size();
  for (std::size_t i = 0; i < count; ++i) {
    if (i > 0) out.append(", ");
    out.append(SerializeStructuredString(list[i].brand));
    out.append(";v=");
    out.append(SerializeStructuredString(list[i].version));
  }
  return out;
}

std::string SerializeStringList(const std::vector<std::string>& values) {
  std::string out;
  const std::size_t count = values.size() > kMaxListEntries ? kMaxListEntries : values.size();
  for (std::size_t i = 0; i < count; ++i) {
    if (i > 0) out.append(", ");
    out.append(SerializeStructuredString(values[i]));
  }
  return out;
}

HttpClientHintHeaders BuildHttpClientHintHeaders(const UserAgentMetadata& m) {
  return HttpClientHintHeaders{
      .sec_ch_ua = SerializeBrandVersionList(m.brands),
      .sec_ch_ua_mobile = SerializeStructuredBoolean(m.mobile),
      .sec_ch_ua_platform = SerializeStructuredString(m.platform),
      .sec_ch_ua_full_version_list = SerializeBrandVersionList(m.full_version_list),
      .sec_ch_ua_full_version = SerializeStructuredString(m.full_version),
      .sec_ch_ua_platform_version = SerializeStructuredString(m.platform_version),
      .sec_ch_ua_arch = SerializeStructuredString(m.architecture),
      .sec_ch_ua_bitness = SerializeStructuredString(m.bitness),
      .sec_ch_ua_model = SerializeStructuredString(m.model),
      .sec_ch_ua_wow64 = SerializeStructuredBoolean(m.wow64),
      .sec_ch_ua_form_factors = SerializeStringList(m.form_factors),
  };
}

NavigatorUADataSnapshot BuildNavigatorUADataSnapshot(const UserAgentMetadata& m) {
  return NavigatorUADataSnapshot{
      .brands = m.brands, .mobile = m.mobile, .platform = m.platform,
      .architecture = m.architecture, .bitness = m.bitness, .form_factors = m.form_factors,
      .full_version_list = m.full_version_list, .model = m.model,
      .platform_version = m.platform_version, .ua_full_version = m.full_version, .wow64 = m.wow64,
  };
}

bool VerifyHttpJsParity(const UserAgentMetadata& m, const HttpClientHintHeaders& h,
                        const NavigatorUADataSnapshot& js) {
  return js.brands == m.brands && js.full_version_list == m.full_version_list &&
         js.mobile == m.mobile && js.platform == m.platform &&
         h.sec_ch_ua == SerializeBrandVersionList(js.brands) &&
         h.sec_ch_ua_mobile == SerializeStructuredBoolean(js.mobile) &&
         h.sec_ch_ua_platform == SerializeStructuredString(js.platform) &&
         h.sec_ch_ua_full_version_list == SerializeBrandVersionList(js.full_version_list) &&
         h.sec_ch_ua_form_factors == SerializeStringList(js.form_factors);
}

std::string BuildCoherentAcceptLanguageHeader(const std::string& primary_locale) {
  static constexpr std::string_view kFallbackHeader = "en-US,en;q=0.9";

  if (primary_locale.empty() || primary_locale.size() > kMaxLocaleInputLength) {
    return std::string(kFallbackHeader);
  }
  const std::string_view trimmed = TrimAsciiWhitespace(primary_locale);
  if (trimmed.empty()) return std::string(kFallbackHeader);

  std::vector<std::string_view> subtags;
  std::size_t pos = 0;
  while (pos <= trimmed.size()) {
    const std::size_t dash = trimmed.find('-', pos);
    const std::string_view part =
        (dash == std::string_view::npos) ? trimmed.substr(pos) : trimmed.substr(pos, dash - pos);
    if (part.empty() || !AllAsciiAlnum(part)) return std::string(kFallbackHeader);
    subtags.push_back(part);
    if (subtags.size() > 4) return std::string(kFallbackHeader);
    if (dash == std::string_view::npos) break;
    pos = dash + 1;
  }

  if (subtags.empty() || subtags[0].size() < 2 || subtags[0].size() > 3 || !AllAsciiAlpha(subtags[0])) {
    return std::string(kFallbackHeader);
  }

  std::string lang;
  lang.reserve(subtags[0].size());
  for (const char ch : subtags[0]) lang.push_back(ToAsciiLower(ch));

  if (subtags.size() == 1) return lang;

  std::string canonical = lang;
  for (std::size_t i = 1; i < subtags.size(); ++i) {
    const std::string_view sub = subtags[i];
    if (sub.size() < 2 || sub.size() > 8) return std::string(kFallbackHeader);
    canonical.push_back('-');
    if (sub.size() == 2 && AllAsciiAlpha(sub)) {
      for (const char ch : sub) canonical.push_back(ToAsciiUpper(ch));
    } else if (sub.size() == 3 && AllAsciiDigit(sub)) {
      canonical.append(sub);
    } else if (sub.size() == 4 && AllAsciiAlpha(sub)) {
      canonical.push_back(ToAsciiUpper(sub[0]));
      for (std::size_t j = 1; j < sub.size(); ++j) canonical.push_back(ToAsciiLower(sub[j]));
    } else {
      for (const char ch : sub) canonical.push_back(ToAsciiLower(ch));
    }
  }

  return canonical + "," + lang + ";q=0.9";
}

bool VerifyClientHintsOsCoherence(const std::string& os_family, const std::string& sec_ch_ua_platform) {
  if (os_family.empty() || os_family.size() > kMaxOsFieldLength ||
      sec_ch_ua_platform.empty() || sec_ch_ua_platform.size() > kMaxOsFieldLength) {
    return false;
  }
  const std::string_view trimmed_family = TrimAsciiWhitespace(os_family);
  if (trimmed_family.empty() || trimmed_family.size() > 16) return false;
  std::string normalized_family;
  normalized_family.reserve(trimmed_family.size());
  for (const char ch : trimmed_family) {
    normalized_family.push_back(ToAsciiLower(ch));
  }

  std::string_view platform = TrimAsciiWhitespace(sec_ch_ua_platform);
  if (platform.size() >= 2 && platform.front() == '"' && platform.back() == '"') {
    platform.remove_prefix(1);
    platform.remove_suffix(1);
  }

  if (normalized_family == "windows") return platform == "Windows";
  if (normalized_family == "macos") return platform == "macOS";
  if (normalized_family == "linux") return platform == "Linux";
  if (normalized_family == "android") return platform == "Android";
  return false;
}

uint32_t ClampHardwareConcurrencyTier(uint32_t raw_cores) noexcept {
  constexpr std::array<uint32_t, 4> kConcurrencyTiers = {2u, 4u, 8u, 16u};
  uint32_t selected = kConcurrencyTiers[0];
  for (const uint32_t tier : kConcurrencyTiers) {
    if (raw_cores >= tier) {
      selected = tier;
    } else {
      break;
    }
  }
  return selected;
}

}  // namespace prism::ua
