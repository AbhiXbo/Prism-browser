// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#include "prism_storage_quota.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <utility>

namespace prism::storage_quota {

namespace {

class SplitMix64 {
 public:
  explicit constexpr SplitMix64(std::uint64_t seed) noexcept : state_(seed) {}

  constexpr std::uint64_t Next() noexcept {
    std::uint64_t z = (state_ += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30U)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27U)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31U);
  }

  constexpr double NextUnit() noexcept {
    constexpr double kScale = 1.0 / 9007199254740992.0;
    return static_cast<double>(Next() >> 11U) * kScale;
  }

  constexpr double RangeDouble(double min_val, double max_val) noexcept {
    return min_val + NextUnit() * (max_val - min_val);
  }

  constexpr std::uint64_t RangeU64(std::uint64_t min_val,
                                   std::uint64_t max_val) noexcept {
    if (max_val <= min_val) {
      return min_val;
    }
    const std::uint64_t diff = max_val - min_val;
    if (diff == std::numeric_limits<std::uint64_t>::max()) {
      return Next();
    }
    const std::uint64_t span = diff + 1ULL;
    return min_val + (Next() % span);
  }

  template <std::size_t N>
  constexpr std::size_t PickIndex(const std::array<std::uint64_t, N>&) noexcept {
    static_assert(N > 0U, "PickIndex requires non-empty array");
    return static_cast<std::size_t>(Next() % N);
  }

 private:
  std::uint64_t state_;
};

constexpr std::uint64_t MixDomainSeed(std::uint64_t base_seed,
                                      std::uint64_t domain_tag) noexcept {
  SplitMix64 rng(base_seed ^ domain_tag);
  return rng.Next();
}

constexpr std::uint64_t kStorageDomainTag = 0x53544F5241474531ULL;
constexpr std::uint64_t kNetworkDomainTag = 0x4E4554574F524B32ULL;
constexpr std::uint64_t kMemoryDomainTag = 0x4D454D4F52593333ULL;

constexpr std::uint64_t kFnv1a64OffsetBasis = 0xCBF29CE484222325ULL;
constexpr std::uint64_t kFnv1a64Prime = 0x00000100000001B3ULL;

constexpr void Fnv1a64UpdateByte(std::uint64_t& hash,
                                 std::uint8_t byte) noexcept {
  hash ^= static_cast<std::uint64_t>(byte);
  hash *= kFnv1a64Prime;
}

void Fnv1a64UpdateField(std::uint64_t& hash, std::string_view field) noexcept {
  std::uint64_t length = static_cast<std::uint64_t>(field.size());
  for (int i = 0; i < 8; ++i) {
    Fnv1a64UpdateByte(hash, static_cast<std::uint8_t>(length & 0xFFU));
    length >>= 8U;
  }
  for (const char ch : field) {
    Fnv1a64UpdateByte(
        hash, static_cast<std::uint8_t>(static_cast<unsigned char>(ch)));
  }
  Fnv1a64UpdateByte(hash, 0xFFU);
}

constexpr std::uint64_t AlignDown(std::uint64_t value,
                                  std::uint64_t alignment) noexcept {
  if (alignment == 0ULL) {
    return value;
  }
  return (value / alignment) * alignment;
}

constexpr bool IsDesktopLike(DeviceClass device_class) noexcept {
  return device_class == DeviceClass::kDesktop ||
         device_class == DeviceClass::kLaptop;
}

constexpr bool IsValidDeviceMemoryBucket(std::uint32_t gb) noexcept {
  return gb == 1U || gb == 2U || gb == 4U || gb == 8U;
}

constexpr std::uint64_t ExpectedJsHeapSizeLimit(
    std::uint32_t device_memory_gb,
    bool is_64bit_process) noexcept {
  if (!is_64bit_process) {
    if (device_memory_gb >= 4U) return 2'172'649'472ULL;
    if (device_memory_gb >= 2U) return 1'096'000'000ULL;
    return 558'000'000ULL;
  }
  if (device_memory_gb >= 8U) return 4'294'705'152ULL;
  if (device_memory_gb >= 4U) return 2'172'649'472ULL;
  if (device_memory_gb >= 2U) return 1'096'000'000ULL;
  return 558'000'000ULL;
}

std::uint64_t SelectNominalDiskBytes(const DeviceProfile& profile,
                                     SplitMix64& rng) noexcept {
  if (profile.nominal_disk_bytes > 0ULL) {
    return profile.nominal_disk_bytes;
  }
  if (IsDesktopLike(profile.device_class)) {
    constexpr std::array<std::uint64_t, 6> kDesktopTiers = {
        256ULL * kDecimalGB, 512ULL * kDecimalGB, 512ULL * kDecimalGB,
        1ULL * kDecimalTB,   1ULL * kDecimalTB,   2ULL * kDecimalTB,
    };
    return kDesktopTiers[rng.PickIndex(kDesktopTiers)];
  }
  constexpr std::array<std::uint64_t, 5> kMobileTiers = {
      128ULL * kDecimalGB, 128ULL * kDecimalGB, 256ULL * kDecimalGB,
      256ULL * kDecimalGB, 512ULL * kDecimalGB,
  };
  return kMobileTiers[rng.PickIndex(kMobileTiers)];
}

void AddIssue(CoherenceReport& report,
              IssueSeverity severity,
              std::string code,
              std::string message) {
  if (severity == IssueSeverity::kError) {
    report.coherent = false;
  }
  report.issues.push_back(CoherenceIssue{severity, std::move(code), std::move(message)});
}

}  // namespace

std::size_t CoherenceReport::ErrorCount() const noexcept {
  std::size_t count = 0U;
  for (const auto& issue : issues) {
    if (issue.severity == IssueSeverity::kError) ++count;
  }
  return count;
}

std::size_t CoherenceReport::WarningCount() const noexcept {
  std::size_t count = 0U;
  for (const auto& issue : issues) {
    if (issue.severity == IssueSeverity::kWarning) ++count;
  }
  return count;
}

std::string_view ToString(DeviceClass device_class) noexcept {
  switch (device_class) {
    case DeviceClass::kDesktop: return "desktop";
    case DeviceClass::kLaptop: return "laptop";
    case DeviceClass::kMobile: return "mobile";
    case DeviceClass::kTablet: return "tablet";
  }
  return "desktop";
}

std::string_view ToString(ConnectionProfile profile) noexcept {
  switch (profile) {
    case ConnectionProfile::kDesktopEthernet: return "desktop-ethernet";
    case ConnectionProfile::kDesktopWifi: return "desktop-wifi";
    case ConnectionProfile::kMobile5G: return "mobile-5g";
    case ConnectionProfile::kMobile4G: return "mobile-4g";
    case ConnectionProfile::kMobile3G: return "mobile-3g";
  }
  return "desktop-ethernet";
}

std::string_view ToString(EffectiveConnectionType type) noexcept {
  switch (type) {
    case EffectiveConnectionType::kSlow2G: return "slow-2g";
    case EffectiveConnectionType::k2G: return "2g";
    case EffectiveConnectionType::k3G: return "3g";
    case EffectiveConnectionType::k4G: return "4g";
  }
  return "4g";
}

std::string_view ToString(ConnectionType type) noexcept {
  switch (type) {
    case ConnectionType::kEthernet: return "ethernet";
    case ConnectionType::kWifi: return "wifi";
    case ConnectionType::kCellular: return "cellular";
    case ConnectionType::kUnknown: return "unknown";
  }
  return "unknown";
}

double QuantizeDownlinkMbps(double raw_mbps) noexcept {
  if (!std::isfinite(raw_mbps) || raw_mbps <= 0.0) return 0.0;
  const double clamped = std::min(raw_mbps, kChromiumMaxDownlinkMbps);
  const double steps = std::round(clamped / kChromiumDownlinkStepMbps);
  return std::min(steps * kChromiumDownlinkStepMbps, kChromiumMaxDownlinkMbps);
}

std::uint32_t QuantizeRttMs(std::uint32_t raw_rtt_ms) noexcept {
  constexpr std::uint32_t kMaxRttMs = 3000U;
  if (raw_rtt_ms >= kMaxRttMs) {
    return kMaxRttMs;
  }
  const std::uint32_t rounded =
      ((raw_rtt_ms + (kChromiumRttStepMs / 2U)) / kChromiumRttStepMs) *
      kChromiumRttStepMs;
  return std::min(rounded, kMaxRttMs);
}

StorageEstimate SynthesizeStorageEstimate(
    const DeviceProfile& profile,
    std::uint64_t origin_usage_hint_bytes) noexcept {
  SplitMix64 rng(MixDomainSeed(profile.seed, kStorageDomainTag));
  const std::uint64_t nominal_disk = SelectNominalDiskBytes(profile, rng);
  const double usable_ratio = IsDesktopLike(profile.device_class)
                                  ? rng.RangeDouble(0.91, 0.97)
                                  : rng.RangeDouble(0.84, 0.91);
  constexpr std::uint64_t kFsBlockAlignment = 4096ULL;
  const std::uint64_t total_volume = AlignDown(
      static_cast<std::uint64_t>(static_cast<double>(nominal_disk) * usable_ratio),
      kFsBlockAlignment);
  const std::uint64_t quota = AlignDown(
      static_cast<std::uint64_t>(static_cast<double>(total_volume) * kChromiumRegularQuotaRatio),
      kFsBlockAlignment);

  StorageEstimate estimate{};
  estimate.total_volume_bytes = total_volume;
  estimate.quota_bytes = quota;
  estimate.persistent_granted = false;

  const std::uint64_t target_usage = std::min<std::uint64_t>(origin_usage_hint_bytes, quota / 4ULL);
  if (target_usage > 0ULL) {
    const std::uint64_t idb = static_cast<std::uint64_t>(static_cast<double>(target_usage) * 0.55);
    const std::uint64_t caches = static_cast<std::uint64_t>(static_cast<double>(target_usage) * 0.40);
    const std::uint64_t idb_plus_caches =
        (idb > std::numeric_limits<std::uint64_t>::max() - caches)
            ? std::numeric_limits<std::uint64_t>::max()
            : (idb + caches);
    const std::uint64_t sw =
        (idb_plus_caches <= target_usage) ? (target_usage - idb_plus_caches) : 0ULL;
    estimate.usage_details.indexed_db_bytes = idb;
    estimate.usage_details.caches_bytes = caches;
    estimate.usage_details.service_worker_registrations_bytes = sw;
    estimate.usage_bytes = estimate.usage_details.Total();
  }
  return estimate;
}

NetworkInformation SynthesizeNetworkInformation(
    const DeviceProfile& profile) noexcept {
  SplitMix64 rng(MixDomainSeed(profile.seed, kNetworkDomainTag));
  NetworkInformation info{};
  switch (profile.connection_profile) {
    case ConnectionProfile::kDesktopEthernet:
      info.effective_type = EffectiveConnectionType::k4G;
      info.connection_type = ConnectionType::kEthernet;
      info.downlink_mbps = kChromiumMaxDownlinkMbps;
      info.rtt_ms = 50U;
      info.save_data = false;
      break;
    case ConnectionProfile::kDesktopWifi:
      info.effective_type = EffectiveConnectionType::k4G;
      info.connection_type = ConnectionType::kWifi;
      info.downlink_mbps = (rng.NextUnit() < 0.70)
                               ? kChromiumMaxDownlinkMbps
                               : QuantizeDownlinkMbps(rng.RangeDouble(6.0, 9.95));
      info.rtt_ms = (rng.NextUnit() < 0.75) ? 50U : 100U;
      info.save_data = false;
      break;
    case ConnectionProfile::kMobile5G:
      info.effective_type = EffectiveConnectionType::k4G;
      info.connection_type = ConnectionType::kCellular;
      info.downlink_mbps = (rng.NextUnit() < 0.65)
                               ? kChromiumMaxDownlinkMbps
                               : QuantizeDownlinkMbps(rng.RangeDouble(7.5, 9.95));
      info.rtt_ms = (rng.NextUnit() < 0.65) ? 50U : 100U;
      info.save_data = profile.save_data_requested;
      break;
    case ConnectionProfile::kMobile4G:
      info.effective_type = EffectiveConnectionType::k4G;
      info.connection_type = ConnectionType::kCellular;
      info.downlink_mbps = QuantizeDownlinkMbps(rng.RangeDouble(2.0, 9.5));
      info.rtt_ms = (rng.NextUnit() < 0.5) ? 100U : 150U;
      info.save_data = profile.save_data_requested;
      break;
    case ConnectionProfile::kMobile3G:
      info.effective_type = EffectiveConnectionType::k3G;
      info.connection_type = ConnectionType::kCellular;
      info.downlink_mbps = QuantizeDownlinkMbps(rng.RangeDouble(0.40, 1.35));
      info.rtt_ms = QuantizeRttMs(static_cast<std::uint32_t>(rng.RangeU64(200ULL, 400ULL)));
      info.save_data = profile.save_data_requested;
      break;
  }
  return info;
}

PerformanceMemory SynthesizePerformanceMemory(
    const DeviceProfile& profile,
    std::uint64_t active_workload_bytes) noexcept {
  SplitMix64 rng(MixDomainSeed(profile.seed, kMemoryDomainTag));
  const std::uint64_t limit =
      ExpectedJsHeapSizeLimit(profile.device_memory_gb, profile.is_64bit_process);
  const double class_base_mb = IsDesktopLike(profile.device_class) ? 22.0 : 12.0;
  const double ram_scale = std::min(static_cast<double>(profile.device_memory_gb), 8.0) * 2.5;
  const double cpu_scale = std::min(static_cast<double>(profile.hardware_concurrency), 16.0) * 0.75;
  const double baseline_total_mb = class_base_mb + ram_scale + cpu_scale + rng.RangeDouble(0.0, 18.0);

  constexpr std::uint64_t kHeapBucketBytes = 65'536ULL;
  constexpr std::uint64_t kMaxU64 = std::numeric_limits<std::uint64_t>::max();
  const std::uint64_t baseline_bytes =
      static_cast<std::uint64_t>(baseline_total_mb * static_cast<double>(kMiB));
  const std::uint64_t raw_total =
      (active_workload_bytes > kMaxU64 - baseline_bytes)
          ? kMaxU64
          : (baseline_bytes + active_workload_bytes);
  const std::uint64_t total = std::clamp<std::uint64_t>(
      AlignDown(raw_total, kHeapBucketBytes),
      8ULL * kMiB,
      AlignDown((limit * 3ULL) / 4ULL, kHeapBucketBytes));
  std::uint64_t used = AlignDown(
      static_cast<std::uint64_t>(static_cast<double>(total) * rng.RangeDouble(0.55, 0.84)),
      kHeapBucketBytes);
  if (used == 0ULL) used = kHeapBucketBytes;
  if (used >= total) used = total - kHeapBucketBytes;

  return PerformanceMemory{limit, total, used};
}

SynthesizedEnvironment SynthesizeEnvironment(
    const DeviceProfile& profile,
    std::uint64_t origin_usage_hint_bytes,
    std::uint64_t active_workload_bytes) noexcept {
  return SynthesizedEnvironment{
      SynthesizeStorageEstimate(profile, origin_usage_hint_bytes),
      SynthesizeNetworkInformation(profile),
      SynthesizePerformanceMemory(profile, active_workload_bytes),
  };
}

CoherenceReport VerifyStorageNetworkCoherence(
    const DeviceProfile& profile,
    const StorageEstimate& storage,
    const NetworkInformation& network,
    const PerformanceMemory& memory) {
  CoherenceReport report{};

  if (!IsValidDeviceMemoryBucket(profile.device_memory_gb)) {
    AddIssue(report, IssueSeverity::kError, "PROFILE_INVALID_DEVICE_MEMORY",
             "device_memory_gb must be 1, 2, 4, or 8 GB.");
  }
  if (profile.hardware_concurrency == 0U || profile.hardware_concurrency > 128U) {
    AddIssue(report, IssueSeverity::kError, "PROFILE_INVALID_CONCURRENCY",
             "hardware_concurrency out of bounds.");
  }
  if (storage.quota_bytes < kMinNonIncognitoQuotaBytes) {
    AddIssue(report, IssueSeverity::kError, "STORAGE_INCOGNITO_LEAK",
             "quota_bytes below 50 GB non-incognito threshold.");
  }
  if (storage.total_volume_bytes == 0ULL) {
    AddIssue(report, IssueSeverity::kError, "STORAGE_ZERO_VOLUME",
             "total_volume_bytes must be non-zero.");
  } else {
    const double actual_ratio = static_cast<double>(storage.quota_bytes) /
                                static_cast<double>(storage.total_volume_bytes);
    if (std::abs(actual_ratio - kChromiumRegularQuotaRatio) > 0.01) {
      AddIssue(report, IssueSeverity::kError, "STORAGE_QUOTA_RATIO_MISMATCH",
               "quota_bytes deviates from Chromium 60% ratio.");
    }
  }
  constexpr std::uint64_t kMaxU64 = std::numeric_limits<std::uint64_t>::max();
  const bool usage_details_overflow =
      (storage.usage_details.indexed_db_bytes >
       kMaxU64 - storage.usage_details.caches_bytes) ||
      ((storage.usage_details.indexed_db_bytes +
        storage.usage_details.caches_bytes) >
       kMaxU64 - storage.usage_details.service_worker_registrations_bytes);
  if (usage_details_overflow || storage.usage_bytes > storage.quota_bytes ||
      storage.usage_details.Total() != storage.usage_bytes) {
    AddIssue(report, IssueSeverity::kError, "STORAGE_USAGE_INCOHERENT",
             "usage_bytes inconsistent with quota or usage_details.");
  }
  if (!std::isfinite(network.downlink_mbps) || network.downlink_mbps < 0.0 ||
      network.downlink_mbps > kChromiumMaxDownlinkMbps + 1e-9 ||
      std::abs(network.downlink_mbps - QuantizeDownlinkMbps(network.downlink_mbps)) > 1e-6) {
    AddIssue(report, IssueSeverity::kError, "NET_DOWNLINK_INVALID",
             "downlink_mbps not quantized to 0.025 Mbps or exceeds 10.0 Mbps.");
  }
  if (network.rtt_ms > 3000U || (network.rtt_ms % kChromiumRttStepMs) != 0U) {
    AddIssue(report, IssueSeverity::kError, "NET_RTT_INVALID",
             "rtt_ms must be <= 3000 and a multiple of 50 ms.");
  }
  if (profile.device_class == DeviceClass::kDesktop &&
      network.connection_type == ConnectionType::kCellular) {
    AddIssue(report, IssueSeverity::kError, "NET_DESKTOP_CELLULAR_MISMATCH",
             "Desktop device cannot report cellular connection.");
  }
  if (profile.device_class == DeviceClass::kMobile &&
      network.connection_type == ConnectionType::kEthernet) {
    AddIssue(report, IssueSeverity::kError, "NET_MOBILE_ETHERNET_MISMATCH",
             "Mobile device cannot report wired ethernet.");
  }
  const std::uint64_t expected_limit =
      ExpectedJsHeapSizeLimit(profile.device_memory_gb, profile.is_64bit_process);
  if (memory.js_heap_size_limit != expected_limit) {
    AddIssue(report, IssueSeverity::kError, "MEM_HEAP_LIMIT_MISMATCH",
             "jsHeapSizeLimit does not match deviceMemory/bitness ceiling.");
  }
  if (memory.used_js_heap_size == 0ULL ||
      memory.used_js_heap_size >= memory.total_js_heap_size ||
      memory.total_js_heap_size >= memory.js_heap_size_limit) {
    AddIssue(report, IssueSeverity::kError, "MEM_HEAP_ORDER_INVALID",
             "Expected 0 < usedJSHeapSize < totalJSHeapSize < jsHeapSizeLimit.");
  }

  return report;
}

CoherenceReport VerifyStorageNetworkCoherence(
    const DeviceProfile& profile,
    const SynthesizedEnvironment& env) {
  return VerifyStorageNetworkCoherence(profile, env.storage, env.network, env.memory);
}

std::uint64_t ComputePartitionedStorageKeyHash(
    const std::string& profile_id,
    const std::string& top_site,
    const std::string& origin) noexcept {
  std::uint64_t hash = kFnv1a64OffsetBasis;
  Fnv1a64UpdateField(hash, "prism.fpi.storage_key.v1");
  Fnv1a64UpdateField(hash, profile_id);
  Fnv1a64UpdateField(hash, top_site);
  Fnv1a64UpdateField(hash, origin);
  return hash;
}

std::uint64_t ClampReportedStorageQuotaBytes(std::uint64_t raw_bytes) noexcept {
  if (raw_bytes == 0ULL) {
    return 0ULL;
  }
  constexpr std::array<std::uint64_t, 11> kCoarseQuotaBucketsGiB = {
      1ULL, 2ULL, 4ULL, 8ULL, 16ULL, 32ULL, 64ULL, 128ULL, 256ULL, 512ULL, 1024ULL,
  };
  std::uint64_t clamped = kCoarseQuotaBucketsGiB.front() * kGiB;
  for (const std::uint64_t bucket_gib : kCoarseQuotaBucketsGiB) {
    const std::uint64_t bucket_bytes = bucket_gib * kGiB;
    if (raw_bytes >= bucket_bytes) {
      clamped = bucket_bytes;
    } else {
      break;
    }
  }
  return clamped;
}

bool IsPartitionedCookieAllowed(bool has_partitioned_attr,
                                bool same_site_none,
                                bool secure_ctx) noexcept {
  return secure_ctx && (!same_site_none || has_partitioned_attr);
}

bool ShouldPurgeBounceTrackerState(std::uint64_t interaction_count,
                                   std::uint64_t redirect_hops) noexcept {
  return interaction_count == 0ULL && redirect_hops > 0ULL;
}

namespace {

constexpr std::uint8_t AsciiToLowerByte(std::uint8_t ch) noexcept {
  return (ch >= 'A' && ch <= 'Z') ? static_cast<std::uint8_t>(ch + ('a' - 'A')) : ch;
}

bool IsValidBroadcastProfileId(std::string_view profile_id) noexcept {
  if (profile_id.empty() || profile_id.size() > 256U) {
    return false;
  }
  for (const char ch : profile_id) {
    const auto byte = static_cast<std::uint8_t>(static_cast<unsigned char>(ch));
    if (byte < 0x21U || byte > 0x7EU) {
      return false;
    }
  }
  return true;
}

bool IsValidBroadcastScheme(std::string_view scheme) noexcept {
  if (scheme.empty() || scheme.size() > 32U) {
    return false;
  }
  const auto first = AsciiToLowerByte(static_cast<std::uint8_t>(scheme[0]));
  if (first < 'a' || first > 'z') {
    return false;
  }
  for (const char ch : scheme) {
    const auto c = AsciiToLowerByte(static_cast<std::uint8_t>(ch));
    const bool ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
                    c == '+' || c == '-' || c == '.';
    if (!ok) {
      return false;
    }
  }
  return true;
}

bool IsValidBroadcastAuthority(std::string_view authority) noexcept {
  if (authority.empty() || authority.size() > 255U) {
    return false;
  }
  if (authority.front() == '.' || authority.back() == '.') {
    return false;
  }
  for (const char ch : authority) {
    const auto byte = static_cast<std::uint8_t>(static_cast<unsigned char>(ch));
    if (byte < 0x21U || byte > 0x7EU ||
        ch == '/' || ch == '?' || ch == '#' || ch == '@' || ch == '*') {
      return false;
    }
  }
  return true;
}

bool IsValidBroadcastTopSite(std::string_view top_site) noexcept {
  if (top_site.empty() || top_site.size() > 288U) {
    return false;
  }
  const std::size_t scheme_sep = top_site.find("://");
  if (scheme_sep != std::string_view::npos) {
    return IsValidBroadcastScheme(top_site.substr(0U, scheme_sep)) &&
           IsValidBroadcastAuthority(top_site.substr(scheme_sep + 3U));
  }
  return IsValidBroadcastAuthority(top_site);
}

std::uint64_t ComputeBroadcastChannelFpiHash(std::string_view profile_id,
                                             std::string_view top_site) noexcept {
  std::uint64_t hash = kFnv1a64OffsetBasis;
  Fnv1a64UpdateField(hash, "prism.fpi.broadcast_channel.v1");
  Fnv1a64UpdateField(hash, profile_id);
  std::uint64_t length = static_cast<std::uint64_t>(top_site.size());
  for (int i = 0; i < 8; ++i) {
    Fnv1a64UpdateByte(hash, static_cast<std::uint8_t>(length & 0xFFU));
    length >>= 8U;
  }
  for (const char ch : top_site) {
    Fnv1a64UpdateByte(
        hash, AsciiToLowerByte(static_cast<std::uint8_t>(static_cast<unsigned char>(ch))));
  }
  Fnv1a64UpdateByte(hash, 0xFFU);
  return hash == 0ULL ? 1ULL : hash;
}

}  // namespace

bool VerifyBroadcastChannelFpiScope(const std::string& profile_a,
                                    const std::string& top_site_a,
                                    const std::string& profile_b,
                                    const std::string& top_site_b) noexcept {
  if (!IsValidBroadcastProfileId(profile_a) || !IsValidBroadcastTopSite(top_site_a) ||
      !IsValidBroadcastProfileId(profile_b) || !IsValidBroadcastTopSite(top_site_b)) {
    return false;
  }
  if (profile_a != profile_b) {
    return false;
  }
  if (top_site_a.size() != top_site_b.size()) {
    return false;
  }
  for (std::size_t i = 0U; i < top_site_a.size(); ++i) {
    if (AsciiToLowerByte(static_cast<std::uint8_t>(static_cast<unsigned char>(top_site_a[i]))) !=
        AsciiToLowerByte(static_cast<std::uint8_t>(static_cast<unsigned char>(top_site_b[i])))) {
      return false;
    }
  }
  const std::uint64_t hash_a = ComputeBroadcastChannelFpiHash(profile_a, top_site_a);
  const std::uint64_t hash_b = ComputeBroadcastChannelFpiHash(profile_b, top_site_b);
  return hash_a != 0ULL && hash_a == hash_b;
}

namespace {

std::string StripControlBytes(std::string_view input) {
  std::string cleaned;
  cleaned.reserve(input.size());
  for (const char ch : input) {
    const auto byte = static_cast<std::uint8_t>(static_cast<unsigned char>(ch));
    if (byte < 0x20U || byte == 0x7FU) {
      continue;
    }
    cleaned.push_back(ch);
  }
  return cleaned;
}

}  // namespace

std::string BuildFpiStorageAccessPartitionKey(const std::string& top_site,
                                              const std::string& embed_origin) {
  constexpr std::size_t kMaxPartitionKeyComponentBytes = 4096U;
  if (top_site.size() > kMaxPartitionKeyComponentBytes ||
      embed_origin.size() > kMaxPartitionKeyComponentBytes) {
    return {};
  }
  const std::string clean_top = StripControlBytes(top_site);
  const std::string clean_embed = StripControlBytes(embed_origin);
  if (clean_top.empty() || clean_embed.empty()) {
    return {};
  }
  std::string key;
  key.reserve(9U + clean_top.size() + 2U + clean_embed.size());
  key.append("fpi_saa::");
  key.append(clean_top);
  key.append("::");
  key.append(clean_embed);
  return key;
}

std::uint32_t QuantizeQuotaEstimateMb(std::uint32_t raw_mb) noexcept {
  constexpr std::uint32_t kMinQuotaMb = 64U;
  constexpr std::uint32_t kMaxQuotaMb = 10240U;
  constexpr std::uint32_t kBucketMb = 64U;
  const std::uint32_t clamped = std::clamp(raw_mb, kMinQuotaMb, kMaxQuotaMb);
  const std::uint32_t quantized = (clamped / kBucketMb) * kBucketMb;
  return std::max(quantized, kMinQuotaMb);
}

}  // namespace prism::storage_quota
