// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#include "prism_wasm_simd_threads.h"

#include <algorithm>
#include <array>
#include <limits>

namespace prism::wasm_simd {

namespace {

constexpr uint64_t kFnv1a64OffsetBasis = 14695981039346656037ULL;
constexpr uint64_t kFnv1a64Prime = 1099511628211ULL;

constexpr uint32_t kF32ExponentMask = 0x7F800000U;
constexpr uint32_t kF32MantissaMask = 0x007FFFFFU;
constexpr uint32_t kF32CanonicalQuietNaN = 0x7FC00000U;

constexpr uint64_t kF64ExponentMask = 0x7FF0000000000000ULL;
constexpr uint64_t kF64MantissaMask = 0x000FFFFFFFFFFFFFULL;
constexpr uint64_t kF64CanonicalQuietNaN = 0x7FF8000000000000ULL;

struct TierDefaults {
  uint32_t reported_concurrency;
  uint32_t max_spawned_workers;
  uint32_t max_pending_tasks;
  uint32_t max_pages_non_shared;
  uint32_t max_pages_shared;
  uint32_t max_total_pages_per_origin;
  uint32_t max_sab_bytes;
  uint32_t wait_timeout_quantum_us;
  uint32_t max_waiters_per_origin;
  bool allow_sab_when_isolated;
  bool allow_growable_sab;
  bool allow_memory64;
};

constexpr TierDefaults GetTierDefaults(ProfileTier tier) noexcept {
  switch (tier) {
    case ProfileTier::kStrict:
      return TierDefaults{2U, 4U, 32U, 4096U, 2048U, 6144U,
                          2048U * kWasmPageSizeBytes, 1000U, 16U, true, false, false};
    case ProfileTier::kBalanced:
      return TierDefaults{4U, 8U, 64U, 16384U, 8192U, 24576U,
                          8192U * kWasmPageSizeBytes, 250U, 64U, true, false, false};
    case ProfileTier::kCompat:
      return TierDefaults{8U, 16U, 128U, 32768U, 16384U, 49152U,
                          16384U * kWasmPageSizeBytes, 100U, 128U, true, true, false};
  }
  return GetTierDefaults(ProfileTier::kStrict);
}

constexpr uint64_t SplitMix64Mix(uint64_t z) noexcept {
  z = (z ^ (z >> 30U)) * 0xBF58476D1CE4E5B9ULL;
  z = (z ^ (z >> 27U)) * 0x94D049BB133111EBULL;
  return z ^ (z >> 31U);
}

void Fnv1aUpdateBytes(uint64_t& hash, const uint8_t* data, size_t size) noexcept {
  if (data == nullptr || size == 0U) return;
  for (size_t i = 0; i < size; ++i) {
    hash ^= static_cast<uint64_t>(data[i]);
    hash *= kFnv1a64Prime;
  }
}

void Fnv1aUpdateU8(uint64_t& hash, uint8_t v) noexcept {
  Fnv1aUpdateBytes(hash, &v, 1U);
}

void Fnv1aUpdateU32(uint64_t& hash, uint32_t v) noexcept {
  const std::array<uint8_t, 4> b = {
      static_cast<uint8_t>(v & 0xFFU),
      static_cast<uint8_t>((v >> 8U) & 0xFFU),
      static_cast<uint8_t>((v >> 16U) & 0xFFU),
      static_cast<uint8_t>((v >> 24U) & 0xFFU),
  };
  Fnv1aUpdateBytes(hash, b.data(), b.size());
}

void Fnv1aUpdateU64(uint64_t& hash, uint64_t v) noexcept {
  const std::array<uint8_t, 8> b = {
      static_cast<uint8_t>(v & 0xFFULL),
      static_cast<uint8_t>((v >> 8U) & 0xFFULL),
      static_cast<uint8_t>((v >> 16U) & 0xFFULL),
      static_cast<uint8_t>((v >> 24U) & 0xFFULL),
      static_cast<uint8_t>((v >> 32U) & 0xFFULL),
      static_cast<uint8_t>((v >> 40U) & 0xFFULL),
      static_cast<uint8_t>((v >> 48U) & 0xFFULL),
      static_cast<uint8_t>((v >> 56U) & 0xFFULL),
  };
  Fnv1aUpdateBytes(hash, b.data(), b.size());
}

std::string ToLowerHex64(uint64_t value) {
  static constexpr char kHexDigits[] = "0123456789abcdef";
  std::string out(16U, '0');
  for (size_t i = 0; i < 16U; ++i) {
    out[i] = kHexDigits[(value >> ((15U - i) * 4U)) & 0xFULL];
  }
  return out;
}

}  // namespace

uint64_t DeriveDeterministicOriginId(std::string_view origin_key,
                                     uint64_t session_nonce) noexcept {
  uint64_t hash = kFnv1a64OffsetBasis;
  static constexpr std::string_view kDomainTag = "prism.v15.wave12.wasm_simd.v1";
  Fnv1aUpdateBytes(hash, reinterpret_cast<const uint8_t*>(kDomainTag.data()),
                   kDomainTag.size());
  Fnv1aUpdateU64(hash, session_nonce);
  Fnv1aUpdateU64(hash, static_cast<uint64_t>(origin_key.size()));
  if (!origin_key.empty()) {
    Fnv1aUpdateBytes(hash, reinterpret_cast<const uint8_t*>(origin_key.data()),
                     origin_key.size());
  }
  return SplitMix64Mix(hash);
}

WasmCapabilityEnvelope BuildNormalizedEnvelope(
    ProfileTier tier,
    const OriginContext& origin,
    const HostHardwareHints& host_hints) noexcept {
  const ProfileTier effective_tier =
      (tier == ProfileTier::kStrict || tier == ProfileTier::kBalanced ||
       tier == ProfileTier::kCompat)
          ? tier
          : ProfileTier::kStrict;
  const TierDefaults defaults = GetTierDefaults(effective_tier);
  WasmCapabilityEnvelope env{};
  env.tier = effective_tier;
  env.deterministic_origin_id =
      DeriveDeterministicOriginId(origin.origin_key, origin.session_nonce);

  const bool isolation_satisfied =
      origin.is_secure_context && origin.is_cross_origin_isolated;
  const bool sab_exposed = isolation_satisfied && defaults.allow_sab_when_isolated;

  env.sab.exposed = sab_exposed;
  env.sab.allow_growable_sab = sab_exposed && defaults.allow_growable_sab;
  env.sab.max_byte_length = sab_exposed ? defaults.max_sab_bytes : 0U;

  env.atomics.exposed = sab_exposed;
  env.atomics.allow_wait = sab_exposed && !origin.is_main_thread;
  env.atomics.allow_wait_async = sab_exposed;
  env.atomics.wait_timeout_quantum_us = defaults.wait_timeout_quantum_us;
  env.atomics.max_waiters_per_origin = sab_exposed ? defaults.max_waiters_per_origin : 0U;

  env.simd.simd128_enabled = host_hints.host_supports_simd128;
  env.simd.canonicalize_nan_payloads = true;
  env.simd.virtual_cache_line_bytes = kCanonicalVirtualCacheLineBytes;

  if (effective_tier == ProfileTier::kStrict) {
    env.simd.relaxed_simd_mode = RelaxedSimdMode::kDisabled;
  } else if (effective_tier == ProfileTier::kBalanced) {
    if (origin.is_allowlisted_trusted_origin &&
        origin.engine_supports_canonical_relaxed_simd_emulation &&
        env.simd.simd128_enabled) {
      env.simd.relaxed_simd_mode = RelaxedSimdMode::kCanonicalEmulatedOnly;
    } else {
      env.simd.relaxed_simd_mode = RelaxedSimdMode::kDisabled;
    }
  } else if (effective_tier == ProfileTier::kCompat) {
    if (origin.engine_supports_canonical_relaxed_simd_emulation && env.simd.simd128_enabled) {
      env.simd.relaxed_simd_mode = RelaxedSimdMode::kCanonicalEmulatedOnly;
    } else if (origin.is_allowlisted_trusted_origin &&
               origin.allow_native_relaxed_simd_override &&
               host_hints.host_supports_relaxed_simd) {
      env.simd.relaxed_simd_mode = RelaxedSimdMode::kNativeAllowed;
    } else {
      env.simd.relaxed_simd_mode = RelaxedSimdMode::kDisabled;
    }
  }

  constexpr uint64_t kConstrainedHostThresholdBytes = 512ULL * 1024ULL * 1024ULL;
  const bool severely_constrained_host =
      host_hints.host_available_memory_bytes > 0ULL &&
      host_hints.host_available_memory_bytes < kConstrainedHostThresholdBytes;

  if (severely_constrained_host) {
    env.memory.max_pages_non_shared = std::min(defaults.max_pages_non_shared, 2048U);
    env.memory.max_pages_shared = std::min(defaults.max_pages_shared, 1024U);
    env.memory.max_total_pages_per_origin = std::min(defaults.max_total_pages_per_origin, 3072U);
  } else {
    env.memory.max_pages_non_shared = defaults.max_pages_non_shared;
    env.memory.max_pages_shared = defaults.max_pages_shared;
    env.memory.max_total_pages_per_origin = defaults.max_total_pages_per_origin;
  }
  if (!sab_exposed) env.memory.max_pages_shared = 0U;
  env.memory.memory64_enabled = defaults.allow_memory64 && host_hints.host_supports_memory64;
  env.memory.require_explicit_max_for_shared = true;

  (void)host_hints.host_logical_cores;
  env.thread_pool.reported_hardware_concurrency = defaults.reported_concurrency;
  env.thread_pool.max_active_wasm_workers = defaults.reported_concurrency;
  env.thread_pool.max_spawned_wasm_workers = defaults.max_spawned_workers;
  env.thread_pool.max_pending_tasks = defaults.max_pending_tasks;
  env.thread_pool.allow_thread_affinity = false;
  env.thread_pool.expose_cache_or_numa_topology = false;
  return env;
}

bool IsFeatureEnabled(WasmFeature feature, const WasmCapabilityEnvelope& env) noexcept {
  switch (feature) {
    case WasmFeature::kSharedArrayBuffer: return env.sab.exposed;
    case WasmFeature::kAtomics: return env.atomics.exposed;
    case WasmFeature::kAtomicsWait: return env.atomics.exposed && env.atomics.allow_wait;
    case WasmFeature::kAtomicsWaitAsync: return env.atomics.exposed && env.atomics.allow_wait_async;
    case WasmFeature::kSimd128: return env.simd.simd128_enabled;
    case WasmFeature::kRelaxedSimd: return env.simd.relaxed_simd_mode != RelaxedSimdMode::kDisabled;
    case WasmFeature::kMemory64: return env.memory.memory64_enabled;
    case WasmFeature::kThreads:
      return env.sab.exposed && env.atomics.exposed &&
             env.memory.max_pages_shared > 0U &&
             env.thread_pool.max_active_wasm_workers > 0U;
  }
  return false;
}

MemoryValidationResult ValidateMemoryDescriptor(
    const WasmMemoryDescriptor& desc,
    const WasmCapabilityEnvelope& env,
    uint32_t current_origin_allocated_pages) noexcept {
  MemoryValidationResult res{};
  if (desc.is_memory64 && !env.memory.memory64_enabled) {
    res.reason = MemoryRejectReason::kMemory64NotAllowed;
    return res;
  }
  if (desc.is_shared) {
    if (!env.sab.exposed || !env.atomics.exposed || env.memory.max_pages_shared == 0U) {
      res.reason = MemoryRejectReason::kSharedNotAllowed;
      return res;
    }
    if (env.memory.require_explicit_max_for_shared && !desc.maximum_pages.has_value()) {
      res.reason = MemoryRejectReason::kSharedRequiresMaximum;
      return res;
    }
  }
  const uint32_t tier_limit = std::min(
      desc.is_shared ? env.memory.max_pages_shared : env.memory.max_pages_non_shared,
      kWasm32SpecMaxPages);
  if (desc.maximum_pages.has_value() && desc.initial_pages > *desc.maximum_pages) {
    res.reason = MemoryRejectReason::kInitialExceedsMaximum;
    return res;
  }
  if (desc.initial_pages > tier_limit) {
    res.reason = MemoryRejectReason::kExceedsInstancePageLimit;
    return res;
  }
  uint32_t effective_max = tier_limit;
  if (desc.maximum_pages.has_value()) {
    if (desc.is_shared && *desc.maximum_pages > tier_limit) {
      res.reason = MemoryRejectReason::kExceedsInstancePageLimit;
      return res;
    }
    effective_max = std::min(*desc.maximum_pages, tier_limit);
  }
  const uint64_t projected =
      static_cast<uint64_t>(current_origin_allocated_pages) + desc.initial_pages;
  if (projected > env.memory.max_total_pages_per_origin) {
    res.reason = MemoryRejectReason::kExceedsOriginPageBudget;
    return res;
  }
  res.allowed = true;
  res.effective_initial_pages = desc.initial_pages;
  res.effective_max_pages = effective_max;
  return res;
}

MemoryValidationResult ValidateMemoryGrow(
    uint32_t current_instance_pages,
    uint32_t delta_pages,
    uint32_t instance_max_pages,
    bool is_shared,
    const WasmCapabilityEnvelope& env,
    uint32_t current_origin_allocated_pages) noexcept {
  MemoryValidationResult res{};
  if (is_shared && (!env.sab.exposed || !env.atomics.exposed || env.memory.max_pages_shared == 0U)) {
    res.reason = MemoryRejectReason::kSharedNotAllowed;
    return res;
  }
  const uint64_t new_pages = static_cast<uint64_t>(current_instance_pages) + delta_pages;
  if (new_pages > kWasm32SpecMaxPages) {
    res.reason = MemoryRejectReason::kPageCountOverflow;
    return res;
  }
  const uint32_t tier_limit = std::min(
      is_shared ? env.memory.max_pages_shared : env.memory.max_pages_non_shared,
      kWasm32SpecMaxPages);
  const uint32_t effective_max = std::min(instance_max_pages, tier_limit);
  if (new_pages > effective_max) {
    res.reason = MemoryRejectReason::kExceedsInstancePageLimit;
    return res;
  }
  const uint64_t new_origin =
      static_cast<uint64_t>(current_origin_allocated_pages) + delta_pages;
  if (new_origin > env.memory.max_total_pages_per_origin) {
    res.reason = MemoryRejectReason::kExceedsOriginPageBudget;
    return res;
  }
  res.allowed = true;
  res.effective_initial_pages = static_cast<uint32_t>(new_pages);
  res.effective_max_pages = effective_max;
  return res;
}

int32_t ClampWasmMaxMemoryPages(int32_t requested_pages,
                                int32_t device_memory_gb) noexcept {
  constexpr int32_t kMinWasmPages = 1;
  constexpr int32_t kTier4GbMaxPages = 16384;
  constexpr int32_t kTier8GbMaxPages = 32768;
  constexpr int32_t kTierHighMaxPages = static_cast<int32_t>(kWasm32SpecMaxPages);

  int32_t tier_cap = kTierHighMaxPages;
  if (device_memory_gb <= 4) {
    tier_cap = kTier4GbMaxPages;
  } else if (device_memory_gb <= 8) {
    tier_cap = kTier8GbMaxPages;
  }
  return std::clamp<int32_t>(requested_pages, kMinWasmPages, tier_cap);
}

std::uint64_t ClampWasmMemory64MaxPages(std::uint64_t raw_pages) noexcept {
  constexpr std::uint64_t kMinMemory64Pages = 16ULL;
  constexpr std::uint64_t kMaxMemory64Pages = 65536ULL;
  return std::clamp<std::uint64_t>(raw_pages, kMinMemory64Pages, kMaxMemory64Pages);
}

uint32_t ClampMultiMemoryCount(uint32_t raw_count) noexcept {
  constexpr uint32_t kMinMultiMemoryCount = 1U;
  constexpr uint32_t kMaxMultiMemoryCount = 4U;
  return std::clamp<uint32_t>(raw_count, kMinMultiMemoryCount, kMaxMultiMemoryCount);
}

std::optional<int64_t> QuantizeAtomicsWaitTimeoutUs(
    std::optional<int64_t> requested_timeout_us,
    const AtomicsPolicy& policy) noexcept {
  if (!requested_timeout_us.has_value()) return std::nullopt;
  const int64_t raw = *requested_timeout_us;
  if (raw <= 0) return 0;
  const int64_t quantum = static_cast<int64_t>(std::max<uint32_t>(policy.wait_timeout_quantum_us, 1U));
  const int64_t max_val = std::numeric_limits<int64_t>::max();
  if (raw > max_val - (quantum - 1)) return (max_val / quantum) * quantum;
  return ((raw + (quantum - 1)) / quantum) * quantum;
}

uint32_t CanonicalizeFloat32NaN(uint32_t raw_bits) noexcept {
  const bool is_nan = ((raw_bits & kF32ExponentMask) == kF32ExponentMask) &&
                      ((raw_bits & kF32MantissaMask) != 0U);
  return is_nan ? kF32CanonicalQuietNaN : raw_bits;
}

uint64_t CanonicalizeFloat64NaN(uint64_t raw_bits) noexcept {
  const bool is_nan = ((raw_bits & kF64ExponentMask) == kF64ExponentMask) &&
                      ((raw_bits & kF64MantissaMask) != 0ULL);
  return is_nan ? kF64CanonicalQuietNaN : raw_bits;
}

std::vector<EngineRuntimeFlag> BuildNormalizedEngineFlags(
    const WasmCapabilityEnvelope& env) {
  std::vector<EngineRuntimeFlag> flags;
  flags.reserve(8U);
  flags.push_back({"--wasm-simd", env.simd.simd128_enabled ? "true" : "false"});
  flags.push_back({"--wasm-relaxed-simd",
                   env.simd.relaxed_simd_mode != RelaxedSimdMode::kDisabled ? "true" : "false"});
  flags.push_back({"--wasm-relaxed-simd-canonical-emulation",
                   env.simd.relaxed_simd_mode == RelaxedSimdMode::kCanonicalEmulatedOnly ? "true" : "false"});
  flags.push_back({"--wasm-memory64", env.memory.memory64_enabled ? "true" : "false"});
  flags.push_back({"--wasm-max-mem-pages", std::to_string(env.memory.max_pages_non_shared)});
  flags.push_back({"--wasm-max-shared-mem-pages", std::to_string(env.memory.max_pages_shared)});
  flags.push_back({"--prism-hardware-concurrency", std::to_string(env.thread_pool.reported_hardware_concurrency)});
  flags.push_back({"--prism-wasm-nan-canonicalize", env.simd.canonicalize_nan_payloads ? "true" : "false"});
  return flags;
}

std::string ComputeEnvelopeSurfaceDigestHex(const WasmCapabilityEnvelope& env) {
  uint64_t h = kFnv1a64OffsetBasis;
  Fnv1aUpdateU8(h, static_cast<uint8_t>(env.tier));
  Fnv1aUpdateU8(h, env.sab.exposed ? 1U : 0U);
  Fnv1aUpdateU32(h, env.sab.max_byte_length);
  Fnv1aUpdateU8(h, env.atomics.exposed ? 1U : 0U);
  Fnv1aUpdateU32(h, env.atomics.wait_timeout_quantum_us);
  Fnv1aUpdateU8(h, env.simd.simd128_enabled ? 1U : 0U);
  Fnv1aUpdateU8(h, static_cast<uint8_t>(env.simd.relaxed_simd_mode));
  Fnv1aUpdateU32(h, env.simd.virtual_cache_line_bytes);
  Fnv1aUpdateU32(h, env.memory.max_pages_non_shared);
  Fnv1aUpdateU32(h, env.memory.max_pages_shared);
  Fnv1aUpdateU32(h, env.memory.max_total_pages_per_origin);
  Fnv1aUpdateU32(h, env.thread_pool.reported_hardware_concurrency);
  Fnv1aUpdateU32(h, env.thread_pool.max_active_wasm_workers);
  return ToLowerHex64(SplitMix64Mix(h));
}

DeterministicThreadPoolGovernor::DeterministicThreadPoolGovernor(
    const WasmCapabilityEnvelope& envelope) noexcept
    : envelope_(envelope) {}

bool DeterministicThreadPoolGovernor::TrySpawnWorker() noexcept {
  std::lock_guard<std::mutex> lock(mu_);
  if (spawned_workers_ >= envelope_.thread_pool.max_spawned_wasm_workers) return false;
  ++spawned_workers_;
  return true;
}

void DeterministicThreadPoolGovernor::ReleaseSpawnedWorker() noexcept {
  std::lock_guard<std::mutex> lock(mu_);
  if (spawned_workers_ > 0U) --spawned_workers_;
}

bool DeterministicThreadPoolGovernor::TryAcquireExecutionSlot() noexcept {
  std::lock_guard<std::mutex> lock(mu_);
  if (active_workers_ >= envelope_.thread_pool.max_active_wasm_workers) return false;
  ++active_workers_;
  return true;
}

void DeterministicThreadPoolGovernor::ReleaseExecutionSlot() noexcept {
  std::lock_guard<std::mutex> lock(mu_);
  if (active_workers_ > 0U) --active_workers_;
}

bool DeterministicThreadPoolGovernor::TryEnqueueTask() noexcept {
  std::lock_guard<std::mutex> lock(mu_);
  if (pending_tasks_ >= envelope_.thread_pool.max_pending_tasks) return false;
  ++pending_tasks_;
  return true;
}

void DeterministicThreadPoolGovernor::CompleteQueuedTask() noexcept {
  std::lock_guard<std::mutex> lock(mu_);
  if (pending_tasks_ > 0U) --pending_tasks_;
}

bool DeterministicThreadPoolGovernor::TryRegisterWaiter() noexcept {
  std::lock_guard<std::mutex> lock(mu_);
  if (active_waiters_ >= envelope_.atomics.max_waiters_per_origin) return false;
  ++active_waiters_;
  return true;
}

void DeterministicThreadPoolGovernor::UnregisterWaiter() noexcept {
  std::lock_guard<std::mutex> lock(mu_);
  if (active_waiters_ > 0U) --active_waiters_;
}

MemoryValidationResult DeterministicThreadPoolGovernor::TryReserveMemory(
    const WasmMemoryDescriptor& desc) noexcept {
  std::lock_guard<std::mutex> lock(mu_);
  const auto res = ValidateMemoryDescriptor(desc, envelope_, allocated_memory_pages_);
  if (res.allowed) allocated_memory_pages_ += res.effective_initial_pages;
  return res;
}

MemoryValidationResult DeterministicThreadPoolGovernor::TryReserveMemoryGrow(
    uint32_t current_instance_pages,
    uint32_t delta_pages,
    uint32_t instance_max_pages,
    bool is_shared) noexcept {
  std::lock_guard<std::mutex> lock(mu_);
  const auto res = ValidateMemoryGrow(
      current_instance_pages, delta_pages, instance_max_pages, is_shared,
      envelope_, allocated_memory_pages_);
  if (res.allowed) allocated_memory_pages_ += delta_pages;
  return res;
}

void DeterministicThreadPoolGovernor::ReleaseMemoryPages(uint32_t pages) noexcept {
  std::lock_guard<std::mutex> lock(mu_);
  allocated_memory_pages_ = (pages >= allocated_memory_pages_) ? 0U : (allocated_memory_pages_ - pages);
}

DeterministicThreadPoolGovernor::UsageSnapshot
DeterministicThreadPoolGovernor::GetUsageSnapshot() const noexcept {
  std::lock_guard<std::mutex> lock(mu_);
  return UsageSnapshot{spawned_workers_, active_workers_, pending_tasks_,
                       active_waiters_, allocated_memory_pages_};
}

}  // namespace prism::wasm_simd
