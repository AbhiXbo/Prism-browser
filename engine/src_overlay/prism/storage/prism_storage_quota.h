// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#ifndef PRISM_STORAGE_QUOTA_H_
#define PRISM_STORAGE_QUOTA_H_

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace prism::storage_quota {

inline constexpr std::string_view kModuleVersion = "8.0.0-wave5";
inline constexpr double kChromiumRegularQuotaRatio = 0.60;
inline constexpr std::uint64_t kDecimalGB = 1'000'000'000ULL;
inline constexpr std::uint64_t kDecimalTB = 1'000'000'000'000ULL;
inline constexpr std::uint64_t kMiB = 1'048'576ULL;
inline constexpr std::uint64_t kGiB = 1'073'741'824ULL;
inline constexpr std::uint64_t kMinNonIncognitoQuotaBytes = 50ULL * kDecimalGB;
inline constexpr double kChromiumMaxDownlinkMbps = 10.0;
inline constexpr double kChromiumDownlinkStepMbps = 0.025;
inline constexpr std::uint32_t kChromiumRttStepMs = 50U;

enum class DeviceClass : std::uint8_t {
  kDesktop = 0,
  kLaptop = 1,
  kMobile = 2,
  kTablet = 3,
};

enum class ConnectionProfile : std::uint8_t {
  kDesktopEthernet = 0,
  kDesktopWifi = 1,
  kMobile5G = 2,
  kMobile4G = 3,
  kMobile3G = 4,
};

enum class EffectiveConnectionType : std::uint8_t {
  kSlow2G = 0,
  k2G = 1,
  k3G = 2,
  k4G = 3,
};

enum class ConnectionType : std::uint8_t {
  kEthernet = 0,
  kWifi = 1,
  kCellular = 2,
  kUnknown = 3,
};

enum class IssueSeverity : std::uint8_t {
  kWarning = 0,
  kError = 1,
};

struct DeviceProfile {
  std::uint64_t seed = 0x505249534D383030ULL;
  DeviceClass device_class = DeviceClass::kDesktop;
  ConnectionProfile connection_profile = ConnectionProfile::kDesktopEthernet;
  std::uint32_t device_memory_gb = 8U;
  std::uint32_t hardware_concurrency = 8U;
  std::uint64_t nominal_disk_bytes = 0ULL;
  bool is_64bit_process = true;
  bool save_data_requested = false;
};

struct StorageUsageDetails {
  std::uint64_t indexed_db_bytes = 0ULL;
  std::uint64_t caches_bytes = 0ULL;
  std::uint64_t service_worker_registrations_bytes = 0ULL;

  [[nodiscard]] constexpr std::uint64_t Total() const noexcept {
    constexpr std::uint64_t kMaxU64 = std::numeric_limits<std::uint64_t>::max();
    const std::uint64_t partial =
        (indexed_db_bytes > kMaxU64 - caches_bytes)
            ? kMaxU64
            : (indexed_db_bytes + caches_bytes);
    return (partial > kMaxU64 - service_worker_registrations_bytes)
               ? kMaxU64
               : (partial + service_worker_registrations_bytes);
  }
};

struct StorageEstimate {
  std::uint64_t total_volume_bytes = 0ULL;
  std::uint64_t quota_bytes = 0ULL;
  std::uint64_t usage_bytes = 0ULL;
  StorageUsageDetails usage_details{};
  bool persistent_granted = false;
};

struct NetworkInformation {
  EffectiveConnectionType effective_type = EffectiveConnectionType::k4G;
  ConnectionType connection_type = ConnectionType::kEthernet;
  double downlink_mbps = 10.0;
  std::uint32_t rtt_ms = 50U;
  bool save_data = false;
};

struct PerformanceMemory {
  std::uint64_t js_heap_size_limit = 0ULL;
  std::uint64_t total_js_heap_size = 0ULL;
  std::uint64_t used_js_heap_size = 0ULL;
};

struct SynthesizedEnvironment {
  StorageEstimate storage{};
  NetworkInformation network{};
  PerformanceMemory memory{};
};

struct CoherenceIssue {
  IssueSeverity severity = IssueSeverity::kError;
  std::string code;
  std::string message;
};

struct CoherenceReport {
  bool coherent = true;
  std::vector<CoherenceIssue> issues;

  [[nodiscard]] std::size_t ErrorCount() const noexcept;
  [[nodiscard]] std::size_t WarningCount() const noexcept;
};

[[nodiscard]] std::string_view ToString(DeviceClass device_class) noexcept;
[[nodiscard]] std::string_view ToString(ConnectionProfile profile) noexcept;
[[nodiscard]] std::string_view ToString(EffectiveConnectionType type) noexcept;
[[nodiscard]] std::string_view ToString(ConnectionType type) noexcept;

[[nodiscard]] double QuantizeDownlinkMbps(double raw_mbps) noexcept;
[[nodiscard]] std::uint32_t QuantizeRttMs(std::uint32_t raw_rtt_ms) noexcept;

[[nodiscard]] StorageEstimate SynthesizeStorageEstimate(
    const DeviceProfile& profile,
    std::uint64_t origin_usage_hint_bytes = 0ULL) noexcept;

[[nodiscard]] NetworkInformation SynthesizeNetworkInformation(
    const DeviceProfile& profile) noexcept;

[[nodiscard]] PerformanceMemory SynthesizePerformanceMemory(
    const DeviceProfile& profile,
    std::uint64_t active_workload_bytes = 0ULL) noexcept;

[[nodiscard]] SynthesizedEnvironment SynthesizeEnvironment(
    const DeviceProfile& profile,
    std::uint64_t origin_usage_hint_bytes = 0ULL,
    std::uint64_t active_workload_bytes = 0ULL) noexcept;

[[nodiscard]] CoherenceReport VerifyStorageNetworkCoherence(
    const DeviceProfile& profile,
    const StorageEstimate& storage,
    const NetworkInformation& network,
    const PerformanceMemory& memory);

[[nodiscard]] CoherenceReport VerifyStorageNetworkCoherence(
    const DeviceProfile& profile,
    const SynthesizedEnvironment& env);

[[nodiscard]] std::uint64_t ComputePartitionedStorageKeyHash(
    const std::string& profile_id,
    const std::string& top_site,
    const std::string& origin) noexcept;

[[nodiscard]] std::uint64_t ClampReportedStorageQuotaBytes(
    std::uint64_t raw_bytes) noexcept;

[[nodiscard]] bool IsPartitionedCookieAllowed(
    bool has_partitioned_attr,
    bool same_site_none,
    bool secure_ctx) noexcept;

[[nodiscard]] bool ShouldPurgeBounceTrackerState(
    std::uint64_t interaction_count,
    std::uint64_t redirect_hops) noexcept;

[[nodiscard]] bool VerifyBroadcastChannelFpiScope(
    const std::string& profile_a,
    const std::string& top_site_a,
    const std::string& profile_b,
    const std::string& top_site_b) noexcept;

[[nodiscard]] std::string BuildFpiStorageAccessPartitionKey(
    const std::string& top_site,
    const std::string& embed_origin);

[[nodiscard]] std::uint32_t QuantizeQuotaEstimateMb(
    std::uint32_t raw_mb) noexcept;

}  // namespace prism::storage_quota

#endif  // PRISM_STORAGE_QUOTA_H_
