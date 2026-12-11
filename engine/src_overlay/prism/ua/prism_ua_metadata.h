// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#ifndef PRISM_BROWSER_UA_PRISM_UA_METADATA_H_
#define PRISM_BROWSER_UA_PRISM_UA_METADATA_H_

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace prism::ua {

enum class BrandVersionType { kMajorVersion, kFullVersion };

struct BrandVersion {
  std::string brand;
  std::string version;
  bool operator==(const BrandVersion&) const = default;
};

using BrandVersionList = std::vector<BrandVersion>;

struct PrismProfileConfig {
  uint32_t major_version = 144;
  std::string full_version = "144.0.7559.116";
  std::string product_brand = "Google Chrome";
  std::string product_major_version;
  std::string product_full_version;
  std::string platform = "Windows";
  std::string platform_version = "19.0.0";
  std::string architecture = "x86";
  std::string bitness = "64";
  std::string model;
  bool mobile = false;
  bool wow64 = false;
  std::vector<std::string> form_factors;
  std::optional<std::string> custom_grease_brand;
  std::optional<std::string> custom_grease_version;
};

struct UserAgentMetadata {
  BrandVersionList brands;
  BrandVersionList full_version_list;
  std::string full_version;
  std::string platform;
  std::string platform_version;
  std::string architecture;
  std::string bitness;
  std::string model;
  bool mobile = false;
  bool wow64 = false;
  std::vector<std::string> form_factors;
  bool operator==(const UserAgentMetadata&) const = default;
};

struct HttpClientHintHeaders {
  std::string sec_ch_ua;
  std::string sec_ch_ua_mobile;
  std::string sec_ch_ua_platform;
  std::string sec_ch_ua_full_version_list;
  std::string sec_ch_ua_full_version;
  std::string sec_ch_ua_platform_version;
  std::string sec_ch_ua_arch;
  std::string sec_ch_ua_bitness;
  std::string sec_ch_ua_model;
  std::string sec_ch_ua_wow64;
  std::string sec_ch_ua_form_factors;
  bool operator==(const HttpClientHintHeaders&) const = default;
};

struct NavigatorUADataSnapshot {
  BrandVersionList brands;
  bool mobile = false;
  std::string platform;
  std::string architecture;
  std::string bitness;
  std::vector<std::string> form_factors;
  BrandVersionList full_version_list;
  std::string model;
  std::string platform_version;
  std::string ua_full_version;
  bool wow64 = false;
  bool operator==(const NavigatorUADataSnapshot&) const = default;
};

uint32_t ParseMajorVersion(std::string_view full_version);
BrandVersion GenerateGreaseBrandVersion(
    uint32_t seed, BrandVersionType version_type,
    const std::optional<std::string>& custom_grease_brand = std::nullopt,
    const std::optional<std::string>& custom_grease_version = std::nullopt);
BrandVersionList GenerateBrandVersionList(
    uint32_t seed, std::string_view chromium_version, std::string_view product_brand,
    std::string_view product_version, BrandVersionType version_type,
    const std::optional<std::string>& custom_grease_brand = std::nullopt,
    const std::optional<std::string>& custom_grease_version = std::nullopt);
std::vector<std::string> ResolveFormFactors(const PrismProfileConfig& config);
UserAgentMetadata BuildUserAgentMetadata(const PrismProfileConfig& config, bool only_low_entropy_ch = false);
std::string SerializeStructuredString(std::string_view value);
std::string SerializeStructuredBoolean(bool value);
std::string SerializeBrandVersionList(const BrandVersionList& list);
std::string SerializeStringList(const std::vector<std::string>& values);
HttpClientHintHeaders BuildHttpClientHintHeaders(const UserAgentMetadata& metadata);
NavigatorUADataSnapshot BuildNavigatorUADataSnapshot(const UserAgentMetadata& metadata);
bool VerifyHttpJsParity(const UserAgentMetadata& metadata,
                        const HttpClientHintHeaders& headers,
                        const NavigatorUADataSnapshot& js_snapshot);
std::string BuildCoherentAcceptLanguageHeader(const std::string& primary_locale);
bool VerifyClientHintsOsCoherence(const std::string& os_family,
                                  const std::string& sec_ch_ua_platform);
uint32_t ClampHardwareConcurrencyTier(uint32_t raw_cores) noexcept;

}  // namespace prism::ua

#endif  // PRISM_BROWSER_UA_PRISM_UA_METADATA_H_
