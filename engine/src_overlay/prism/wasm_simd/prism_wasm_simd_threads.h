// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#ifndef PRISM_WASM_SIMD_PRISM_WASM_SIMD_THREADS_H_
#define PRISM_WASM_SIMD_PRISM_WASM_SIMD_THREADS_H_

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace prism::wasm_simd {

inline constexpr uint32_t kWasmPageSizeBytes = 65536U;
inline constexpr uint32_t kWasm32SpecMaxPages = 65536U;
inline constexpr uint32_t kCanonicalVirtualCacheLineBytes = 64U;
inline constexpr std::string_view kPrismWasmModuleVersion = "15.0.0-wave12";

enum class ProfileTier : uint8_t {
  kStrict = 0,
  kBalanced = 1,
  kCompat = 2,
};

enum class RelaxedSimdMode : uint8_t {
  kDisabled = 0,
  kCanonicalEmulatedOnly = 1,
  kNativeAllowed = 2,
};

enum class WasmFeature : uint8_t {
  kSharedArrayBuffer = 0,
  kAtomics = 1,
  kAtomicsWait = 2,
  kAtomicsWaitAsync = 3,
  kSimd128 = 4,
  kRelaxedSimd = 5,
  kMemory64 = 6,
  kThreads = 7,
};

enum class MemoryRejectReason : uint8_t {
  kNone = 0,
  kSharedNotAllowed = 1,
  kSharedRequiresMaximum = 2,
  kMemory64NotAllowed = 3,
  kInitialExceedsMaximum = 4,
  kExceedsInstancePageLimit = 5,
  kExceedsOriginPageBudget = 6,
  kPageCountOverflow = 7,
};

struct OriginContext {
  std::string_view origin_key;
  uint64_t session_nonce = 0;
  bool is_secure_context = false;
  bool is_cross_origin_isolated = false;
  bool is_main_thread = true;
  bool is_allowlisted_trusted_origin = false;
  bool engine_supports_canonical_relaxed_simd_emulation = false;
  bool allow_native_relaxed_simd_override = false;
};

struct HostHardwareHints {
  uint32_t host_logical_cores = 4;
  bool host_supports_simd128 = true;
  bool host_supports_relaxed_simd = false;
  bool host_supports_memory64 = false;
  uint64_t host_available_memory_bytes = 4ULL * 1024ULL * 1024ULL * 1024ULL;
};

struct SharedArrayBufferPolicy {
  bool exposed = false;
  bool allow_growable_sab = false;
  uint32_t max_byte_length = 0;
};

struct AtomicsPolicy {
  bool exposed = false;
  bool allow_wait = false;
  bool allow_wait_async = false;
  uint32_t wait_timeout_quantum_us = 1000U;
  uint32_t max_waiters_per_origin = 0;
};

struct SimdPolicy {
  bool simd128_enabled = false;
  RelaxedSimdMode relaxed_simd_mode = RelaxedSimdMode::kDisabled;
  bool canonicalize_nan_payloads = true;
  uint32_t virtual_cache_line_bytes = kCanonicalVirtualCacheLineBytes;
};

struct WasmMemoryPolicy {
  uint32_t max_pages_non_shared = 0;
  uint32_t max_pages_shared = 0;
  uint32_t max_total_pages_per_origin = 0;
  bool memory64_enabled = false;
  bool require_explicit_max_for_shared = true;
};

struct ThreadPoolPolicy {
  uint32_t reported_hardware_concurrency = 2;
  uint32_t max_active_wasm_workers = 2;
  uint32_t max_spawned_wasm_workers = 4;
  uint32_t max_pending_tasks = 32;
  bool allow_thread_affinity = false;
  bool expose_cache_or_numa_topology = false;
};

struct WasmCapabilityEnvelope {
  ProfileTier tier = ProfileTier::kBalanced;
  uint64_t deterministic_origin_id = 0;
  SharedArrayBufferPolicy sab;
  AtomicsPolicy atomics;
  SimdPolicy simd;
  WasmMemoryPolicy memory;
  ThreadPoolPolicy thread_pool;
};

struct WasmMemoryDescriptor {
  uint32_t initial_pages = 0;
  std::optional<uint32_t> maximum_pages;
  bool is_shared = false;
  bool is_memory64 = false;
};

struct MemoryValidationResult {
  bool allowed = false;
  MemoryRejectReason reason = MemoryRejectReason::kNone;
  uint32_t effective_initial_pages = 0;
  uint32_t effective_max_pages = 0;
};

struct EngineRuntimeFlag {
  std::string name;
  std::string value;
};

[[nodiscard]] uint64_t DeriveDeterministicOriginId(std::string_view origin_key,
                                                   uint64_t session_nonce) noexcept;

[[nodiscard]] WasmCapabilityEnvelope BuildNormalizedEnvelope(
    ProfileTier tier,
    const OriginContext& origin,
    const HostHardwareHints& host_hints) noexcept;

[[nodiscard]] bool IsFeatureEnabled(WasmFeature feature,
                                    const WasmCapabilityEnvelope& env) noexcept;

[[nodiscard]] MemoryValidationResult ValidateMemoryDescriptor(
    const WasmMemoryDescriptor& desc,
    const WasmCapabilityEnvelope& env,
    uint32_t current_origin_allocated_pages) noexcept;

[[nodiscard]] MemoryValidationResult ValidateMemoryGrow(
    uint32_t current_instance_pages,
    uint32_t delta_pages,
    uint32_t instance_max_pages,
    bool is_shared,
    const WasmCapabilityEnvelope& env,
    uint32_t current_origin_allocated_pages) noexcept;

[[nodiscard]] int32_t ClampWasmMaxMemoryPages(
    int32_t requested_pages,
    int32_t device_memory_gb) noexcept;

[[nodiscard]] std::uint64_t ClampWasmMemory64MaxPages(
    std::uint64_t raw_pages) noexcept;

[[nodiscard]] uint32_t ClampMultiMemoryCount(uint32_t raw_count) noexcept;

[[nodiscard]] std::optional<int64_t> QuantizeAtomicsWaitTimeoutUs(
    std::optional<int64_t> requested_timeout_us,
    const AtomicsPolicy& policy) noexcept;

[[nodiscard]] uint32_t CanonicalizeFloat32NaN(uint32_t raw_bits) noexcept;
[[nodiscard]] uint64_t CanonicalizeFloat64NaN(uint64_t raw_bits) noexcept;

[[nodiscard]] std::vector<EngineRuntimeFlag> BuildNormalizedEngineFlags(
    const WasmCapabilityEnvelope& env);

[[nodiscard]] std::string ComputeEnvelopeSurfaceDigestHex(
    const WasmCapabilityEnvelope& env);

class DeterministicThreadPoolGovernor {
 public:
  explicit DeterministicThreadPoolGovernor(
      const WasmCapabilityEnvelope& envelope) noexcept;

  DeterministicThreadPoolGovernor(const DeterministicThreadPoolGovernor&) = delete;
  DeterministicThreadPoolGovernor& operator=(
      const DeterministicThreadPoolGovernor&) = delete;

  [[nodiscard]] const WasmCapabilityEnvelope& envelope() const noexcept {
    return envelope_;
  }

  [[nodiscard]] bool TrySpawnWorker() noexcept;
  void ReleaseSpawnedWorker() noexcept;
  [[nodiscard]] bool TryAcquireExecutionSlot() noexcept;
  void ReleaseExecutionSlot() noexcept;
  [[nodiscard]] bool TryEnqueueTask() noexcept;
  void CompleteQueuedTask() noexcept;
  [[nodiscard]] bool TryRegisterWaiter() noexcept;
  void UnregisterWaiter() noexcept;
  [[nodiscard]] MemoryValidationResult TryReserveMemory(
      const WasmMemoryDescriptor& desc) noexcept;
  [[nodiscard]] MemoryValidationResult TryReserveMemoryGrow(
      uint32_t current_instance_pages,
      uint32_t delta_pages,
      uint32_t instance_max_pages,
      bool is_shared) noexcept;
  void ReleaseMemoryPages(uint32_t pages) noexcept;

  struct UsageSnapshot {
    uint32_t spawned_workers = 0;
    uint32_t active_workers = 0;
    uint32_t pending_tasks = 0;
    uint32_t active_waiters = 0;
    uint32_t allocated_memory_pages = 0;
  };

  [[nodiscard]] UsageSnapshot GetUsageSnapshot() const noexcept;

 private:
  const WasmCapabilityEnvelope envelope_;
  mutable std::mutex mu_;
  uint32_t spawned_workers_ = 0;
  uint32_t active_workers_ = 0;
  uint32_t pending_tasks_ = 0;
  uint32_t active_waiters_ = 0;
  uint32_t allocated_memory_pages_ = 0;
};

}  // namespace prism::wasm_simd

#endif  // PRISM_WASM_SIMD_PRISM_WASM_SIMD_THREADS_H_
