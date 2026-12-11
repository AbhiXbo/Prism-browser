// SPDX-License-Identifier: MIT OR Apache-2.0
#include "prism_webgpu_wgsl_limits.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace prism::webgpu_wgsl {
namespace {

constexpr uint64_t kFnvOffsetBasis = 14695981039346656037ULL;
constexpr uint64_t kFnvPrime = 1099511628211ULL;

constexpr uint64_t SplitMix64(uint64_t& state) noexcept {
  state += 0x9E3779B97F4A7C15ULL;
  uint64_t z = state;
  z = (z ^ (z >> 30u)) * 0xBF58476D1CE4E5B9ULL;
  z = (z ^ (z >> 27u)) * 0x94D049BB133111EBULL;
  return z ^ (z >> 31u);
}

constexpr uint64_t MixSeed(uint64_t seed, uint64_t domain_salt) noexcept {
  uint64_t state = seed ^ domain_salt;
  return SplitMix64(state);
}

constexpr bool IsPowerOfTwo(uint32_t value) noexcept {
  return value != 0u && (value & (value - 1u)) == 0u;
}

constexpr void HashU64(uint64_t& h, uint64_t value) noexcept {
  for (unsigned i = 0; i < 8u; ++i) {
    h ^= static_cast<uint64_t>((value >> (i * 8u)) & 0xFFu);
    h *= kFnvPrime;
  }
}

void HashString(uint64_t& h, std::string_view str) noexcept {
  HashU64(h, static_cast<uint64_t>(str.size()));
  for (char c : str) {
    h ^= static_cast<uint64_t>(static_cast<uint8_t>(c));
    h *= kFnvPrime;
  }
}

constexpr bool IsValidOsPlatform(OsPlatform os) noexcept {
  switch (os) {
    case OsPlatform::kWindows10:
    case OsPlatform::kWindows11:
    case OsPlatform::kMacOS:
    case OsPlatform::kLinux:
      return true;
  }
  return false;
}

constexpr bool IsValidGpuHardwareTier(GpuHardwareTier tier) noexcept {
  switch (tier) {
    case GpuHardwareTier::kNvidiaRtx:
    case GpuHardwareTier::kNvidiaGtx:
    case GpuHardwareTier::kAmdRadeonRx:
    case GpuHardwareTier::kAppleM1:
    case GpuHardwareTier::kAppleM2:
    case GpuHardwareTier::kAppleM3:
    case GpuHardwareTier::kAppleM4:
    case GpuHardwareTier::kIntelIrisXe:
      return true;
  }
  return false;
}

std::string ToLowerAscii(std::string_view str) {
  std::string out;
  out.reserve(str.size());
  for (char c : str) {
    const unsigned char uc = static_cast<unsigned char>(c);
    out.push_back(
        (uc >= 'A' && uc <= 'Z') ? static_cast<char>(uc + ('a' - 'A')) : c);
  }
  return out;
}

constexpr bool IsAsciiSpace(char c) noexcept {
  return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}

constexpr bool HasControlChar(std::string_view sv) noexcept {
  for (char c : sv) {
    const unsigned char uc = static_cast<unsigned char>(c);
    if (uc < 0x20U || uc == 0x7FU) return true;
  }
  return false;
}

constexpr std::string_view TrimAsciiWhitespace(std::string_view sv) noexcept {
  while (!sv.empty() && IsAsciiSpace(sv.front())) sv.remove_prefix(1);
  while (!sv.empty() && IsAsciiSpace(sv.back())) sv.remove_suffix(1);
  return sv;
}

constexpr std::array<std::string_view, 4> kSupportedStorageTextureBackends = {{
    "d3d11",
    "metal",
    "vulkan",
    "opengl",
}};

constexpr std::array<std::string_view, 7> kStandardStorageTextureFormats = {{
    "rgba8unorm",
    "rgba8snorm",
    "rgba16float",
    "rgba32float",
    "r32uint",
    "r32sint",
    "r32float",
}};

constexpr std::array<std::string_view, kGpuFeatureCount> kFeatureNames = {{
    "core-features-and-limits",
    "depth-clip-control",
    "depth32float-stencil8",
    "texture-compression-bc",
    "texture-compression-bc-sliced-3d",
    "texture-compression-etc2",
    "texture-compression-astc",
    "texture-compression-astc-sliced-3d",
    "timestamp-query",
    "indirect-first-instance",
    "shader-f16",
    "rg11b10ufloat-renderable",
    "bgra8unorm-storage",
    "float32-filterable",
    "float32-blendable",
    "clip-distances",
    "dual-source-blending",
    "subgroups",
}};

constexpr bool IsAppleSilicon(GpuHardwareTier tier) noexcept {
  return tier == GpuHardwareTier::kAppleM1 ||
         tier == GpuHardwareTier::kAppleM2 ||
         tier == GpuHardwareTier::kAppleM3 ||
         tier == GpuHardwareTier::kAppleM4;
}

GpuSupportedLimits MakeBaselineTierLimits() noexcept {
  GpuSupportedLimits limits = GetWebGpuDefaultLimits();
  limits.max_texture_dimension_1d = 16384u;
  limits.max_texture_dimension_2d = 16384u;
  limits.max_texture_dimension_3d = 2048u;
  limits.max_texture_array_layers = 2048u;
  limits.max_compute_workgroup_storage_size = 32768u;
  limits.max_compute_invocations_per_workgroup = 1024u;
  limits.max_compute_workgroup_size_x = 1024u;
  limits.max_compute_workgroup_size_y = 1024u;
  limits.max_storage_buffers_in_vertex_stage = 8u;
  limits.max_storage_textures_in_vertex_stage = 4u;
  limits.max_storage_textures_in_fragment_stage = 8u;
  return limits;
}

void EnableCommonCoreFeatures(GpuSupportedFeatures& features, PrivacyPolicy privacy) noexcept {
  features.Enable(GpuFeatureName::kCoreFeaturesAndLimits);
  features.Enable(GpuFeatureName::kDepthClipControl);
  features.Enable(GpuFeatureName::kDepth32FloatStencil8);
  features.Enable(GpuFeatureName::kIndirectFirstInstance);
  features.Enable(GpuFeatureName::kRg11b10ufloatRenderable);
  features.Enable(GpuFeatureName::kBgra8unormStorage);
  features.Enable(GpuFeatureName::kFloat32Filterable);
  features.Enable(GpuFeatureName::kClipDistances);
  features.Enable(GpuFeatureName::kDualSourceBlending);
  if (privacy == PrivacyPolicy::kBalancedCompatibility) {
    features.Enable(GpuFeatureName::kTimestampQuery);
  }
}

}  // namespace

std::size_t GpuSupportedFeatures::Count() const noexcept {
  return static_cast<std::size_t>(std::popcount(bits_));
}

std::vector<std::string_view> GpuSupportedFeatures::ToSpecNames() const {
  std::vector<std::string_view> out;
  out.reserve(Count());
  for (std::size_t i = 0; i < kGpuFeatureCount; ++i) {
    const auto f = static_cast<GpuFeatureName>(i);
    if (Has(f)) out.push_back(ToSpecFeatureName(f));
  }
  return out;
}

std::string_view ToString(OsPlatform os) noexcept {
  switch (os) {
    case OsPlatform::kWindows10: return "windows-10";
    case OsPlatform::kWindows11: return "windows-11";
    case OsPlatform::kMacOS:     return "macos";
    case OsPlatform::kLinux:     return "linux";
  }
  return "unknown";
}

std::string_view ToString(GpuHardwareTier tier) noexcept {
  switch (tier) {
    case GpuHardwareTier::kNvidiaRtx:   return "nvidia-rtx";
    case GpuHardwareTier::kNvidiaGtx:   return "nvidia-gtx";
    case GpuHardwareTier::kAmdRadeonRx: return "amd-radeon-rx";
    case GpuHardwareTier::kAppleM1:     return "apple-m1";
    case GpuHardwareTier::kAppleM2:     return "apple-m2";
    case GpuHardwareTier::kAppleM3:     return "apple-m3";
    case GpuHardwareTier::kAppleM4:     return "apple-m4";
    case GpuHardwareTier::kIntelIrisXe: return "intel-iris-xe";
  }
  return "unknown";
}

std::string_view ToSpecFeatureName(GpuFeatureName feature) noexcept {
  const auto idx = static_cast<std::size_t>(feature);
  return idx < kGpuFeatureCount ? kFeatureNames[idx] : "";
}

bool IsCoherentOsGpuPair(OsPlatform os, GpuHardwareTier tier) noexcept {
  if (!IsValidOsPlatform(os) || !IsValidGpuHardwareTier(tier)) {
    return false;
  }
  return (os == OsPlatform::kMacOS) ? IsAppleSilicon(tier) : !IsAppleSilicon(tier);
}

GpuHardwareTier SelectDeterministicTierForOs(OsPlatform os, uint64_t session_seed) noexcept {
  const uint64_t r = MixSeed(session_seed, 0x505249534D544945ULL);
  if (os == OsPlatform::kMacOS) {
    constexpr std::array<GpuHardwareTier, 4> kMacTiers = {{
        GpuHardwareTier::kAppleM1, GpuHardwareTier::kAppleM2,
        GpuHardwareTier::kAppleM3, GpuHardwareTier::kAppleM4,
    }};
    return kMacTiers[static_cast<std::size_t>(r % kMacTiers.size())];
  }
  constexpr std::array<GpuHardwareTier, 4> kDesktopTiers = {{
      GpuHardwareTier::kNvidiaRtx, GpuHardwareTier::kNvidiaGtx,
      GpuHardwareTier::kAmdRadeonRx, GpuHardwareTier::kIntelIrisXe,
  }};
  return kDesktopTiers[static_cast<std::size_t>(r % kDesktopTiers.size())];
}

GpuHardwareTier ResolveCoherentTier(OsPlatform os, GpuHardwareTier requested, uint64_t session_seed) noexcept {
  return IsCoherentOsGpuPair(os, requested) ? requested : SelectDeterministicTierForOs(os, session_seed);
}

GpuSupportedLimits GetWebGpuDefaultLimits() noexcept {
  return GpuSupportedLimits{};
}

NormalizedWebGpuProfile SynthesizeProfile(const ProfileConfig& config) {
  NormalizedWebGpuProfile profile;
  profile.os = config.os;
  profile.privacy = config.privacy;
  profile.tier = ResolveCoherentTier(config.os, config.tier, config.session_seed);
  profile.os_gpu_was_coerced = (profile.tier != config.tier);

  const uint64_t arch_rng = MixSeed(
      config.session_seed,
      0x415243485F53454CUL ^ (static_cast<uint64_t>(profile.os) << 8u) ^ static_cast<uint64_t>(profile.tier));

  auto& info = profile.adapter_info;
  auto& limits = profile.limits;
  auto& features = profile.features;
  auto& wgsl = profile.wgsl_precision;

  limits = MakeBaselineTierLimits();
  EnableCommonCoreFeatures(features, config.privacy);

  switch (profile.tier) {
    case GpuHardwareTier::kNvidiaRtx: {
      const bool is_ada = (arch_rng & 1u) != 0u;
      info.vendor = "nvidia";
      info.architecture = is_ada ? "ada-lovelace" : "ampere";
      if (config.privacy == PrivacyPolicy::kBalancedCompatibility) {
        info.device = is_ada ? "rtx-4000-series" : "rtx-3000-series";
        info.description = "Prism Normalized NVIDIA RTX";
      }
      info.subgroup_min_size = 32u;
      info.subgroup_max_size = 32u;
      limits.max_buffer_size = is_ada ? 4294967296ULL : 2147483648ULL;
      limits.max_storage_buffer_binding_size = is_ada ? 2147483644ULL : 1073741824ULL;
      limits.min_storage_buffer_offset_alignment = 32u;
      limits.max_vertex_attributes = 30u;
      features.Enable(GpuFeatureName::kTextureCompressionBc);
      features.Enable(GpuFeatureName::kTextureCompressionBcSliced3d);
      features.Enable(GpuFeatureName::kShaderF16);
      features.Enable(GpuFeatureName::kFloat32Blendable);
      features.Enable(GpuFeatureName::kSubgroups);
      wgsl.canonical_subgroup_size = 32u;
      wgsl.subgroup_min_size = 32u;
      wgsl.subgroup_max_size = 32u;
      wgsl.subgroups_enabled = true;
      wgsl.f16_supported = true;
      break;
    }
    case GpuHardwareTier::kNvidiaGtx: {
      info.vendor = "nvidia";
      info.architecture = (arch_rng & 1u) != 0u ? "turing" : "pascal";
      info.subgroup_min_size = 32u;
      info.subgroup_max_size = 32u;
      limits.max_buffer_size = 1073741824ULL;
      limits.max_storage_buffer_binding_size = 536870912ULL;
      features.Enable(GpuFeatureName::kTextureCompressionBc);
      features.Enable(GpuFeatureName::kSubgroups);
      wgsl.canonical_subgroup_size = 32u;
      wgsl.subgroup_min_size = 32u;
      wgsl.subgroup_max_size = 32u;
      wgsl.subgroups_enabled = true;
      break;
    }
    case GpuHardwareTier::kAmdRadeonRx: {
      info.vendor = "amd";
      info.architecture = (arch_rng & 1u) != 0u ? "rdna-3" : "rdna-2";
      info.subgroup_min_size = 32u;
      info.subgroup_max_size = 64u;
      limits.max_buffer_size = 2147483648ULL;
      limits.max_storage_buffer_binding_size = 1073741824ULL;
      features.Enable(GpuFeatureName::kTextureCompressionBc);
      features.Enable(GpuFeatureName::kShaderF16);
      features.Enable(GpuFeatureName::kSubgroups);
      wgsl.canonical_subgroup_size = 32u;
      wgsl.subgroup_min_size = 32u;
      wgsl.subgroup_max_size = 64u;
      wgsl.subgroups_enabled = true;
      wgsl.f16_supported = true;
      break;
    }
    case GpuHardwareTier::kAppleM1:
    case GpuHardwareTier::kAppleM2:
    case GpuHardwareTier::kAppleM3:
    case GpuHardwareTier::kAppleM4: {
      info.vendor = "apple";
      info.architecture = (profile.tier == GpuHardwareTier::kAppleM3 || profile.tier == GpuHardwareTier::kAppleM4)
                              ? "metal-3"
                              : "common-3";
      info.subgroup_min_size = 32u;
      info.subgroup_max_size = 32u;
      limits.max_buffer_size = 2147483648ULL;
      limits.max_storage_buffer_binding_size = 1073741824ULL;
      features.Enable(GpuFeatureName::kTextureCompressionBc);
      features.Enable(GpuFeatureName::kTextureCompressionEtc2);
      features.Enable(GpuFeatureName::kTextureCompressionAstc);
      features.Enable(GpuFeatureName::kShaderF16);
      features.Enable(GpuFeatureName::kSubgroups);
      wgsl.canonical_subgroup_size = 32u;
      wgsl.subgroup_min_size = 32u;
      wgsl.subgroup_max_size = 32u;
      wgsl.subgroups_enabled = true;
      wgsl.f16_supported = true;
      break;
    }
    case GpuHardwareTier::kIntelIrisXe: {
      info.vendor = "intel";
      info.architecture = "gen-12lp";
      info.subgroup_min_size = 8u;
      info.subgroup_max_size = 32u;
      limits.max_buffer_size = 1073741824ULL;
      limits.max_storage_buffer_binding_size = 536870912ULL;
      features.Enable(GpuFeatureName::kTextureCompressionBc);
      features.Enable(GpuFeatureName::kShaderF16);
      features.Enable(GpuFeatureName::kSubgroups);
      wgsl.canonical_subgroup_size = 16u;
      wgsl.subgroup_min_size = 8u;
      wgsl.subgroup_max_size = 32u;
      wgsl.subgroups_enabled = true;
      wgsl.f16_supported = true;
      break;
    }
  }
  return profile;
}

DeviceNegotiationResult NegotiateDevice(
    const NormalizedWebGpuProfile& adapter_profile,
    const RequiredLimitsRequest& required_limits,
    const GpuSupportedFeatures& required_features) {
  DeviceNegotiationResult res;
  if ((required_features.RawMask() & ~adapter_profile.features.RawMask()) != 0u) {
    res.accepted = false;
    res.error_message = "Requested feature is not supported by normalized adapter profile";
    return res;
  }

  GpuSupportedLimits granted = GetWebGpuDefaultLimits();
  if (required_limits.max_texture_dimension_2d.has_value()) {
    const uint32_t req = *required_limits.max_texture_dimension_2d;
    if (req > adapter_profile.limits.max_texture_dimension_2d) {
      res.accepted = false;
      res.error_message = "maxTextureDimension2D exceeds normalized adapter limit";
      return res;
    }
    granted.max_texture_dimension_2d = (std::max)(req, granted.max_texture_dimension_2d);
  }
  if (required_limits.max_buffer_size.has_value()) {
    const uint64_t req = *required_limits.max_buffer_size;
    if (req > adapter_profile.limits.max_buffer_size) {
      res.accepted = false;
      res.error_message = "maxBufferSize exceeds normalized adapter limit";
      return res;
    }
    granted.max_buffer_size = (std::max)(req, granted.max_buffer_size);
  }
  if (required_limits.min_uniform_buffer_offset_alignment.has_value()) {
    const uint32_t req = *required_limits.min_uniform_buffer_offset_alignment;
    if (!IsPowerOfTwo(req) || req < adapter_profile.limits.min_uniform_buffer_offset_alignment) {
      res.accepted = false;
      res.error_message = "Invalid minUniformBufferOffsetAlignment";
      return res;
    }
    granted.min_uniform_buffer_offset_alignment = (std::min)(req, granted.min_uniform_buffer_offset_alignment);
  }

  res.accepted = true;
  res.granted_limits = granted;
  res.granted_features = required_features;
  return res;
}

float NormalizeWgslF32(float value, const WgslPrecisionProfile& precision) noexcept {
  uint32_t bits = std::bit_cast<uint32_t>(value);
  const uint32_t exp = (bits >> 23u) & 0xFFu;
  const uint32_t frac = bits & 0x7FFFFFu;
  if (exp == 0xFFu && frac != 0u && precision.canonicalize_nan_payloads) {
    return std::bit_cast<float>(0x7FC00000u);  // canonical quiet NaN
  }
  if (exp == 0u && frac != 0u && precision.f32_subnormals == SubnormalMode::kFlushToZero) {
    bits &= 0x80000000u;
    value = std::bit_cast<float>(bits);
  }
  if (precision.normalize_negative_zero && bits == 0x80000000u) {
    return 0.0f;
  }
  return value;
}

std::array<uint32_t, 4> NormalizeSubgroupBallot(
    std::array<uint32_t, 4> ballot, const WgslPrecisionProfile& precision) noexcept {
  if (!precision.mask_subgroup_ballot_upper_lanes) return ballot;
  const uint32_t width = std::min<uint32_t>(precision.canonical_subgroup_size, 128u);
  for (uint32_t w = 0; w < 4u; ++w) {
    const uint32_t start = w * 32u;
    if (width <= start) {
      ballot[w] = 0u;
    } else if (width < start + 32u) {
      const uint32_t rem = width - start;
      ballot[w] &= (uint32_t{1} << rem) - 1u;
    }
  }
  return ballot;
}

ValidationResult ValidateProfile(const NormalizedWebGpuProfile& profile) {
  if (!IsCoherentOsGpuPair(profile.os, profile.tier)) {
    return ValidationResult{false, "Incoherent OS x GPU hardware tier pair"};
  }
  if (!IsPowerOfTwo(profile.limits.min_uniform_buffer_offset_alignment) ||
      !IsPowerOfTwo(profile.limits.min_storage_buffer_offset_alignment)) {
    return ValidationResult{false, "Buffer offset alignments must be powers of two"};
  }
  if (profile.limits.max_storage_buffer_binding_size > profile.limits.max_buffer_size) {
    return ValidationResult{false, "maxStorageBufferBindingSize exceeds maxBufferSize"};
  }
  return ValidationResult{true, ""};
}

uint64_t ComputeProfileFingerprint(const NormalizedWebGpuProfile& profile) noexcept {
  uint64_t h = kFnvOffsetBasis;
  HashU64(h, static_cast<uint64_t>(profile.os));
  HashU64(h, static_cast<uint64_t>(profile.tier));
  HashString(h, profile.adapter_info.vendor);
  HashString(h, profile.adapter_info.architecture);
  HashU64(h, profile.limits.max_buffer_size);
  HashU64(h, profile.features.RawMask());
  HashU64(h, profile.wgsl_precision.canonical_subgroup_size);
  return h;
}

F32DeterminismTier ClassifyF32DeterminismTier(
    const WgslPrecisionProfile& precision) noexcept {
  if (precision.disable_fma_contraction &&
      precision.canonicalize_nan_payloads &&
      precision.f32_subnormals == SubnormalMode::kFlushToZero &&
      precision.transcendental_quantize_bits >= 2u &&
      precision.max_transcendental_ulp <= 3u &&
      precision.mask_subgroup_ballot_upper_lanes) {
    return F32DeterminismTier::kStrictDeterministic;
  }
  if (precision.canonicalize_nan_payloads &&
      precision.max_transcendental_ulp <= 4u &&
      precision.mask_subgroup_ballot_upper_lanes) {
    return F32DeterminismTier::kBalancedDeterministic;
  }
  return F32DeterminismTier::kUnconstrained;
}

ShaderSubgroupCoherenceResult VerifyShaderSubgroupCoherence(
    std::string_view gpu_vendor,
    uint32_t subgroup_size,
    std::optional<OsPlatform> os,
    const WgslPrecisionProfile* precision) {
  ShaderSubgroupCoherenceResult res{};
  const WgslPrecisionProfile eff = precision ? *precision : WgslPrecisionProfile{};
  res.f32_tier = ClassifyF32DeterminismTier(eff);

  if (os.has_value() && !IsValidOsPlatform(*os)) {
    res.reason = "Unsupported or out-of-range OS platform";
    return res;
  }
  if (gpu_vendor.empty()) {
    res.reason = "GPU vendor must not be empty";
    return res;
  }

  const std::string vendor = ToLowerAscii(gpu_vendor);
  bool os_ok = true;
  bool size_ok = false;

  if (vendor == "nvidia") {
    res.expected_min_subgroup_size = 32u;
    res.expected_max_subgroup_size = 32u;
    os_ok = !os.has_value() || (*os != OsPlatform::kMacOS);
    size_ok = (subgroup_size == 32u);
  } else if (vendor == "apple") {
    res.expected_min_subgroup_size = 32u;
    res.expected_max_subgroup_size = 32u;
    os_ok = !os.has_value() || (*os == OsPlatform::kMacOS);
    size_ok = (subgroup_size == 32u);
  } else if (vendor == "amd") {
    res.expected_min_subgroup_size = 32u;
    res.expected_max_subgroup_size = 64u;
    os_ok = !os.has_value() || (*os != OsPlatform::kMacOS);
    size_ok = (subgroup_size == 32u || subgroup_size == 64u);
  } else if (vendor == "intel") {
    res.expected_min_subgroup_size = 8u;
    res.expected_max_subgroup_size = 32u;
    os_ok = !os.has_value() || (*os != OsPlatform::kMacOS);
    size_ok = (subgroup_size == 8u || subgroup_size == 16u || subgroup_size == 32u);
  } else {
    res.reason = "Unsupported GPU vendor";
    return res;
  }

  if (!os_ok) {
    res.reason = "GPU vendor is incoherent with target OS platform";
    return res;
  }
  if (!IsPowerOfTwo(subgroup_size) || !size_ok) {
    res.reason = "Subgroup size is incoherent with GPU vendor hardware tier";
    return res;
  }
  if (res.f32_tier == F32DeterminismTier::kUnconstrained) {
    res.reason = "WGSL f32 determinism tier is unconstrained";
    return res;
  }
  if (precision != nullptr) {
    if (precision->canonical_subgroup_size != subgroup_size ||
        precision->subgroup_min_size != res.expected_min_subgroup_size ||
        precision->subgroup_max_size != res.expected_max_subgroup_size) {
      res.reason = "WGSL precision profile subgroup bounds mismatch vendor tier";
      return res;
    }
  }

  // Verify f32 normalization and subgroup ballot lane-masking invariants.
  const uint32_t nan_bits =
      std::bit_cast<uint32_t>(NormalizeWgslF32(std::bit_cast<float>(0x7FC12345u), eff));
  if (nan_bits != 0x7FC00000u) {
    res.reason = "WGSL f32 NaN payload canonicalization failed";
    return res;
  }
  if (res.f32_tier == F32DeterminismTier::kStrictDeterministic) {
    const uint32_t ftz_bits =
        std::bit_cast<uint32_t>(NormalizeWgslF32(std::bit_cast<float>(0x00000001u), eff));
    if (ftz_bits != 0x00000000u) {
      res.reason = "WGSL f32 subnormal flush-to-zero invariant failed";
      return res;
    }
  }

  WgslPrecisionProfile ballot_prof = eff;
  ballot_prof.canonical_subgroup_size = subgroup_size;
  const auto masked = NormalizeSubgroupBallot(
      {0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu}, ballot_prof);
  const uint32_t active_lanes =
      static_cast<uint32_t>(std::popcount(masked[0])) +
      static_cast<uint32_t>(std::popcount(masked[1])) +
      static_cast<uint32_t>(std::popcount(masked[2])) +
      static_cast<uint32_t>(std::popcount(masked[3]));
  if (active_lanes != subgroup_size) {
    res.reason = "WGSL subgroup ballot lane mask mismatch";
    return res;
  }

  res.coherent = true;
  res.reason = "OK";
  return res;
}

ShaderSubgroupCoherenceResult VerifyShaderSubgroupCoherence(
    const NormalizedWebGpuProfile& profile) {
  auto res = VerifyShaderSubgroupCoherence(
      profile.adapter_info.vendor,
      profile.wgsl_precision.canonical_subgroup_size,
      profile.os,
      &profile.wgsl_precision);
  if (!res.coherent) {
    return res;
  }
  if (profile.adapter_info.subgroup_min_size != res.expected_min_subgroup_size ||
      profile.adapter_info.subgroup_max_size != res.expected_max_subgroup_size) {
    res.coherent = false;
    res.reason = "Adapter info subgroup bounds mismatch vendor tier";
  }
  return res;
}

bool VerifyStorageTextureFormatAnchor(
    const std::string& gpu_backend,
    const std::string& texture_format) {
  if (gpu_backend.empty() || texture_format.empty()) return false;
  if (HasControlChar(gpu_backend) || HasControlChar(texture_format)) return false;

  const std::string_view trimmed_backend = TrimAsciiWhitespace(gpu_backend);
  const std::string_view trimmed_format = TrimAsciiWhitespace(texture_format);
  if (trimmed_backend.empty() || trimmed_format.empty()) return false;

  const std::string normalized_backend = ToLowerAscii(trimmed_backend);
  const bool backend_ok = std::any_of(
      kSupportedStorageTextureBackends.begin(),
      kSupportedStorageTextureBackends.end(),
      [&normalized_backend](std::string_view b) { return b == normalized_backend; });
  if (!backend_ok) return false;

  const std::string normalized_format = ToLowerAscii(trimmed_format);
  return std::any_of(
      kStandardStorageTextureFormats.begin(),
      kStandardStorageTextureFormats.end(),
      [&normalized_format](std::string_view f) { return f == normalized_format; });
}

std::uint32_t ClampComputeWorkgroupInvocations(
    std::uint32_t raw_invocations) noexcept {
  if (raw_invocations < 512U) {
    return 256U;
  }
  if (raw_invocations < 1024U) {
    return 512U;
  }
  return 1024U;
}

uint32_t ClampWorkgroupStorageBytes(
    uint32_t raw_bytes,
    uint32_t tier_max_bytes) noexcept {
  const uint32_t effective_cap = (std::max)(tier_max_bytes, 16384U);
  const uint32_t bounded = (std::min)(raw_bytes, effective_cap);
  if (bounded >= 65536U) {
    return 65536U;
  }
  if (bounded >= 49152U) {
    return 49152U;
  }
  if (bounded >= 32768U) {
    return 32768U;
  }
  return 16384U;
}

}  // namespace prism::webgpu_wgsl
