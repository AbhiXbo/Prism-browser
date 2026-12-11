/*
 * Prism Browser v0.1.0-alpha.89 — C-ABI Foreign Function Interface Implementation
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Links directly against the real C++20 engine overlay modules.
 */

#define PRISM_CABI_BUILDING 1
#include "prism_cabi.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "prism/audio/prism_audio_farbler.h"
#include "prism/autofill_vault/prism_autofill_isolation.h"
#include "prism/canvas/prism_canvas_farbler.h"
#include "prism/cursor_biometrics/prism_cursor_biometrics.h"
#include "prism/fonts/prism_fonts_metrics.h"
#include "prism/webgpu/prism_webgpu_adapter.h"
#include "prism/hardware_bus/prism_nfc_serial_midi_guard.h"
#include "prism/intl/prism_intl_collator_locale.h"
#include "prism/math/prism_math_float_precision.h"
#include "prism/rects/prism_client_rects.h"
#include "prism/screen/prism_screen_viewport.h"
#include "prism/storage/prism_storage_quota.h"
#include "prism/timing/prism_performance_timing.h"
#include "prism/timezone/prism_timezone_icu.h"
#include "prism/tls/prism_tls_ja4_profile.h"
#include "prism/ua/prism_ua_metadata.h"
#include "prism/wasm_simd/prism_wasm_simd_threads.h"
#include "prism/webauthn_fido2/prism_webauthn_fido2_guard.h"
#include "prism/webgl/prism_webgl_limits.h"
#include "prism/webgl2/prism_webgl2_shader_precision.h"
#include "prism/webgpu_wgsl/prism_webgpu_wgsl_limits.h"
#include "prism/webrtc/prism_webrtc_sdp.h"
#include "prism/webrtc_codec/prism_webrtc_codec_caps.h"

namespace {

constexpr std::size_t kMaxCabiStringBytes = 4096u;

bool ValidateBoundedCString(const char* s, std::string_view* out_sv,
                            std::size_t max_len = kMaxCabiStringBytes) noexcept {
  if (s == nullptr) {
    return false;
  }
  const void* nul = std::memchr(s, '\0', max_len + 1u);
  if (nul == nullptr) {
    return false;
  }
  const std::size_t len =
      static_cast<std::size_t>(static_cast<const char*>(nul) - s);
  if (len == 0u) {
    return false;
  }
  if (out_sv != nullptr) {
    *out_sv = std::string_view(s, len);
  }
  return true;
}

prism::autofill_vault::OriginScope ParseOriginScope(std::string_view profile,
                                                    std::string_view orig) {
  prism::autofill_vault::OriginScope sc;
  if (profile.empty() || orig.empty()) return sc;
  sc.profile_id = std::string(profile);
  auto sep = orig.find("://");
  if (sep == std::string_view::npos) return sc;
  sc.origin_scheme = std::string(orig.substr(0, sep));
  std::string_view rest = orig.substr(sep + 3);
  auto slash = rest.find('/');
  if (slash != std::string_view::npos) rest = rest.substr(0, slash);
  auto colon = rest.rfind(':');
  if (colon != std::string_view::npos) {
    sc.origin_host = std::string(rest.substr(0, colon));
    const std::string_view port_sv = rest.substr(colon + 1);
    std::uint32_t parsed_port = 0u;
    const auto [ptr, ec] =
        std::from_chars(port_sv.data(), port_sv.data() + port_sv.size(), parsed_port);
    if (ec == std::errc() && ptr == port_sv.data() + port_sv.size() &&
        parsed_port >= 1u && parsed_port <= 65535u) {
      sc.origin_port = static_cast<std::uint16_t>(parsed_port);
    } else {
      sc.origin_port = 0u;
    }
  } else {
    sc.origin_host = std::string(rest);
    sc.origin_port = prism::autofill_vault::DefaultPortForScheme(sc.origin_scheme);
  }
  return sc;
}

std::string ToLowerAscii(std::string_view input) {
  std::string out;
  out.reserve(input.size());
  for (char ch : input) {
    out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
  }
  return out;
}

bool ContainsToken(const std::string& haystack_lower, std::string_view needle_lower) {
  return haystack_lower.find(needle_lower) != std::string::npos;
}

}  // namespace

extern "C" {

const char* prism_engine_version(void) {
  return "0.1.0-alpha.89";
}

int32_t prism_engine_module_count(void) {
  return 35;
}

int32_t prism_biometrics_generate_trajectory(
    uint64_t seed, double x0, double y0, double x1, double y1,
    double target_w, char* out_json_buf, size_t buf_len) {
  if (!std::isfinite(x0) || !std::isfinite(y0) || !std::isfinite(x1) ||
      !std::isfinite(y1) || !std::isfinite(target_w) || target_w <= 0.0) {
    return PRISM_ERR_INVALID_ARG;
  }
  if (out_json_buf == nullptr && buf_len > 0u) {
    return PRISM_ERR_INVALID_ARG;
  }
  if (out_json_buf != nullptr && buf_len == 0u) {
    return PRISM_ERR_BUFFER_TOO_SMALL;
  }
  try {
    prism::cursor_biometrics::SessionRng rng(seed);
    prism::cursor_biometrics::CursorTrajectoryGenerator gen;
    auto samples = gen.Generate({x0, y0}, {x1, y1}, rng, 0.0, target_w);

    std::string json = "[";
    char item[128];
    for (std::size_t i = 0; i < samples.size(); ++i) {
      if (i > 0) json.push_back(',');
      const int n = std::snprintf(
          item, sizeof(item), "{\"x\":%.2f,\"y\":%.2f,\"t_ms\":%.2f}",
          samples[i].x, samples[i].y, samples[i].timestamp_ms);
      if (n < 0 || static_cast<std::size_t>(n) >= sizeof(item)) {
        return PRISM_ERR_INTERNAL;
      }
      json.append(item, static_cast<std::size_t>(n));
    }
    json.push_back(']');

    const std::size_t needed = json.size() + 1u;
    if (needed > static_cast<std::size_t>(std::numeric_limits<int32_t>::max())) {
      return PRISM_ERR_INTERNAL;
    }
    if (out_json_buf == nullptr) {
      return static_cast<int32_t>(needed);
    }
    if (buf_len < needed) {
      return PRISM_ERR_BUFFER_TOO_SMALL;
    }
    std::memcpy(out_json_buf, json.data(), needed);
    return static_cast<int32_t>(json.size());
  } catch (...) {
    return PRISM_ERR_INTERNAL;
  }
}

int32_t prism_autofill_check_scope(const char* profile_a, const char* origin_a,
                                   const char* profile_b, const char* origin_b) {
  std::string_view pa, oa, pb, ob;
  if (!ValidateBoundedCString(profile_a, &pa) ||
      !ValidateBoundedCString(origin_a, &oa) ||
      !ValidateBoundedCString(profile_b, &pb) ||
      !ValidateBoundedCString(origin_b, &ob)) {
    return PRISM_ERR_INVALID_ARG;
  }
  try {
    auto sa = ParseOriginScope(pa, oa);
    auto sb = ParseOriginScope(pb, ob);
    if (!sa.IsValid() || !sb.IsValid()) {
      return 0;
    }
    return sa.ExactMatch(sb) ? 1 : 0;
  } catch (...) {
    return PRISM_ERR_INTERNAL;
  }
}

int32_t prism_webauthn_test_isolation(const char* profile_id, const char* rp_id,
                                      const char* attacker_profile_id) {
  std::string_view prof_sv, rp_sv, atk_sv;
  if (!ValidateBoundedCString(profile_id, &prof_sv) ||
      !ValidateBoundedCString(rp_id, &rp_sv) ||
      !ValidateBoundedCString(attacker_profile_id, &atk_sv)) {
    return PRISM_ERR_INVALID_ARG;
  }
  try {
    prism::webauthn_fido2::WebAuthnFido2Guard guard(0x505249534DULL);
    prism::webauthn_fido2::MakeCredentialRequest mk;
    mk.profile_id = std::string(prof_sv);
    mk.rp_id = std::string(rp_sv);
    mk.user_handle_hex = "707269736d";
    mk.client_data_hash_hex = "deadbeef";
    mk.user_present = true;
    mk.user_verified = true;
    auto created = guard.MakeCredential(mk);
    if (!created.Ok()) {
      return PRISM_ERR_INVALID_ARG;
    }

    prism::webauthn_fido2::GetAssertionRequest atk;
    atk.profile_id = std::string(atk_sv);
    atk.rp_id = std::string(rp_sv);
    atk.credential_id_hex = created.credential_id_hex;
    atk.client_data_hash_hex = "cafebabe";
    atk.user_present = true;
    atk.user_verified = true;
    auto res = guard.GetAssertion(atk);
    return (!res.Ok() && res.status == prism::webauthn_fido2::CtapStatus::kDeniedCrossProfile)
               ? 1
               : 0;
  } catch (...) {
    return PRISM_ERR_INTERNAL;
  }
}

int32_t prism_hardware_bus_is_blocked(const char* surface_id) {
  std::string_view sv;
  if (!ValidateBoundedCString(surface_id, &sv)) {
    return PRISM_ERR_INVALID_ARG;
  }
  prism::hardware_bus::BusSurface surf = prism::hardware_bus::BusSurface::kWebSerial;
  if (sv == "webnfc") surf = prism::hardware_bus::BusSurface::kWebNfc;
  else if (sv == "webserial") surf = prism::hardware_bus::BusSurface::kWebSerial;
  else if (sv == "webmidi") surf = prism::hardware_bus::BusSurface::kWebMidi;
  else if (sv == "webxr") surf = prism::hardware_bus::BusSurface::kWebXr;
  else return 1;

  try {
    prism::hardware_bus::HardwareBusIsolationGuard guard(
        prism::hardware_bus::BusPolicyMode::kBlockAll);
    auto dec = guard.EvaluateRequest("prof-default", "https://example.com", surf, true, true);
    return dec.allowed ? 0 : 1;
  } catch (...) {
    return PRISM_ERR_INTERNAL;
  }
}

int32_t prism_canvas_verify_determinism(uint64_t seed, int32_t width, int32_t height) {
  if (width <= 0 || height <= 0 || width > 4096 || height > 4096) {
    return PRISM_ERR_INVALID_ARG;
  }
  try {
    const std::uint32_t w = static_cast<std::uint32_t>(width);
    const std::uint32_t h = static_cast<std::uint32_t>(height);
    const std::size_t pixel_count = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
    std::vector<std::uint8_t> base(pixel_count * 4u);
    for (std::uint32_t y = 0; y < h; ++y) {
      for (std::uint32_t x = 0; x < w; ++x) {
        const std::size_t idx =
            (static_cast<std::size_t>(y) * static_cast<std::size_t>(w) +
             static_cast<std::size_t>(x)) * 4u;
        base[idx + 0u] = static_cast<std::uint8_t>(32u + ((x * 7u + y * 3u) % 192u));
        base[idx + 1u] = static_cast<std::uint8_t>(48u + ((x * 5u + y * 11u) % 176u));
        base[idx + 2u] = static_cast<std::uint8_t>(64u + ((x * 13u + y * 5u) % 160u));
        base[idx + 3u] = 255u;
      }
    }

    prism::canvas::FarbleConfig cfg{};
    cfg.sample_period = static_cast<std::uint32_t>(
        std::min<std::size_t>(64u, std::max<std::size_t>(1u, pixel_count / 16u)));
    prism::canvas::CanvasFarbler farbler(cfg);

    std::vector<std::uint8_t> run_a = base;
    std::vector<std::uint8_t> run_b = base;
    std::vector<std::uint8_t> run_other = base;

    constexpr std::string_view kOrigin = "https://prism-verify.example";
    prism::canvas::MutablePixelBufferView view_a{std::span<std::uint8_t>(run_a), w, h, 0};
    prism::canvas::MutablePixelBufferView view_b{std::span<std::uint8_t>(run_b), w, h, 0};
    prism::canvas::MutablePixelBufferView view_other{std::span<std::uint8_t>(run_other), w, h, 0};
    prism::canvas::PixelBufferView view_base{std::span<const std::uint8_t>(base), w, h, 0};

    const auto stats_a = farbler.FarbleInPlace(view_a, seed, kOrigin);
    const auto stats_b = farbler.FarbleInPlace(view_b, seed, kOrigin);
    const uint64_t distinct_seed = seed ^ 0x9e3779b97f4a7c15ULL;
    const auto stats_other = farbler.FarbleInPlace(view_other, distinct_seed, kOrigin);

    if (stats_a.perturbed_pixels == 0u || stats_b.perturbed_pixels == 0u ||
        stats_other.perturbed_pixels == 0u) {
      return 0;
    }

    const auto digest_a = prism::canvas::CanvasFarbler::ComputeBufferDigest(view_a.AsConst());
    const auto digest_b = prism::canvas::CanvasFarbler::ComputeBufferDigest(view_b.AsConst());
    const bool deterministic = (run_a == run_b) && (digest_a == digest_b);

    const auto delta = prism::canvas::CanvasFarbler::VerifyVisualDelta(view_base, view_a.AsConst());
    const auto cross = prism::canvas::CanvasFarbler::VerifyCrossOriginUnlinkability(
        view_a.AsConst(), view_other.AsConst());
    const bool distinct_diverges = cross.valid && cross.unlinkable && (run_a != run_other);

    return (deterministic && delta.valid && distinct_diverges) ? 1 : 0;
  } catch (...) {
    return PRISM_ERR_INTERNAL;
  }
}

int32_t prism_tls_validate_ja4_profile(const char* os_family) {
  std::string_view os_sv;
  if (!ValidateBoundedCString(os_family, &os_sv)) {
    return PRISM_ERR_INVALID_ARG;
  }
  try {
    const std::string normalized = ToLowerAscii(os_sv);
    prism::tls::ProfileSynthesisOptions opts{};
    opts.chromium_milestone = prism::tls::kMaxChromiumMilestone;
    opts.has_sni_domain = true;
    opts.enable_grease = true;
    opts.permute_extensions = true;
    opts.include_alps = true;
    opts.include_ech = true;

    if (normalized == "windows") {
      opts.seed = 0x57494E3131544C53ULL;
    } else if (normalized == "macos") {
      opts.seed = 0x4D41434F53544C53ULL;
    } else if (normalized == "linux") {
      opts.seed = 0x4C494E5558544C53ULL;
    } else if (normalized == "android") {
      opts.seed = 0x414E44524F544C53ULL;
    } else {
      return 0;
    }

    const auto profile = prism::tls::SynthesizeChromiumProfile(opts);
    const auto ja4 = prism::tls::ComputeJa4Detailed(profile.tls);
    const auto parity = prism::tls::VerifyTlsHttp2Parity(profile);

    const bool ja4_valid =
        parity.ok &&
        ja4.ja4_a.size() == 10u &&
        ja4.ja4_b.size() == 12u &&
        ja4.ja4_c.size() == 12u &&
        ja4.ja4 == parity.computed_ja4 &&
        ja4.ja4_a.starts_with("t13d") &&
        !parity.computed_akamai_h2.empty();

    return ja4_valid ? 1 : 0;
  } catch (...) {
    return PRISM_ERR_INTERNAL;
  }
}

int32_t prism_audio_verify_determinism(uint64_t seed, int32_t sample_rate) {
  if (sample_rate <= 0) {
    return PRISM_ERR_INVALID_ARG;
  }
  try {
    constexpr std::size_t kSampleCount = 256u;
    std::vector<float> base(kSampleCount);
    for (std::size_t i = 0; i < kSampleCount; ++i) {
      const double phase = static_cast<double>(i + 1u) * 0.137;
      base[i] = static_cast<float>(0.5 * std::sin(phase));
    }

    prism::audio::AudioFarbler farbler{};
    std::vector<float> run_a = base;
    std::vector<float> run_b = base;
    std::vector<float> run_other = base;

    constexpr std::string_view kOrigin = "https://prism-verify.example";
    const double rate = static_cast<double>(sample_rate);
    const prism::audio::FarbleContext ctx_a{seed, kOrigin, rate, 0u};
    const prism::audio::FarbleContext ctx_b{seed, kOrigin, rate, 0u};
    const prism::audio::FarbleContext ctx_other{seed ^ 0x9e3779b97f4a7c15ULL, kOrigin, rate, 0u};

    farbler.FarbleChannelData(std::span<float>(run_a), ctx_a);
    farbler.FarbleChannelData(std::span<float>(run_b), ctx_b);
    farbler.FarbleChannelData(std::span<float>(run_other), ctx_other);

    const std::uint64_t hash_base = prism::audio::HashFloatBuffer(base);
    const std::uint64_t hash_a = prism::audio::HashFloatBuffer(run_a);
    const std::uint64_t hash_b = prism::audio::HashFloatBuffer(run_b);
    const std::uint64_t hash_other = prism::audio::HashFloatBuffer(run_other);

    const bool perturbed = (run_a != base) && (hash_a != hash_base);
    const bool deterministic = (run_a == run_b) && (hash_a == hash_b);
    const bool distinct_diverges = (run_a != run_other) && (hash_a != hash_other);

    bool bounded = true;
    const double max_allowed = static_cast<double>(prism::audio::kDefaultMaxEpsilon) + 1e-7;
    for (std::size_t i = 0; i < kSampleCount; ++i) {
      const double diff = std::fabs(static_cast<double>(run_a[i]) - static_cast<double>(base[i]));
      if (!std::isfinite(run_a[i]) || diff > max_allowed) {
        bounded = false;
        break;
      }
    }

    return (perturbed && deterministic && distinct_diverges && bounded) ? 1 : 0;
  } catch (...) {
    return PRISM_ERR_INTERNAL;
  }
}

int32_t prism_fonts_verify_os_allowlist(const char* os_family, const char* font_name) {
  std::string_view os_sv, font_sv;
  if (!ValidateBoundedCString(os_family, &os_sv) ||
      !ValidateBoundedCString(font_name, &font_sv)) {
    return PRISM_ERR_INVALID_ARG;
  }
  try {
    const std::string normalized = ToLowerAscii(os_sv);
    prism::fonts::TargetOS target_os = prism::fonts::TargetOS::kWindows11;
    if (normalized == "windows") {
      target_os = prism::fonts::TargetOS::kWindows11;
    } else if (normalized == "macos") {
      target_os = prism::fonts::TargetOS::kMacOS15Sequoia;
    } else if (normalized == "linux") {
      target_os = prism::fonts::TargetOS::kUbuntuLinux;
    } else if (normalized == "android") {
      target_os = prism::fonts::TargetOS::kAndroid15;
    } else {
      return 0;
    }

    return prism::fonts::IsFontAllowed(target_os, font_sv, true) ? 1 : 0;
  } catch (...) {
    return PRISM_ERR_INTERNAL;
  }
}

int32_t prism_rects_verify_determinism(uint64_t seed, double width, double height) {
  if (!std::isfinite(width) || !std::isfinite(height) || width <= 0.0 || height <= 0.0) {
    return PRISM_ERR_INVALID_ARG;
  }
  try {
    const prism::privacy::DomRect orig =
        prism::privacy::DomRect::FromXYWH(12.5, 24.25, width, height);
    if (!std::isfinite(orig.right) || !std::isfinite(orig.bottom)) {
      return PRISM_ERR_INVALID_ARG;
    }

    constexpr std::string_view kOrigin = "https://prism-verify.example";
    constexpr uint64_t kDomPathHash = 0x505249534D524543ULL;
    const prism::privacy::FarbleKey key_a{seed, kOrigin, kDomPathHash};
    const prism::privacy::FarbleKey key_b{seed, kOrigin, kDomPathHash};
    const prism::privacy::FarbleKey key_other{
        seed ^ 0x9e3779b97f4a7c15ULL, kOrigin, kDomPathHash};

    const auto rect_a = prism::privacy::FarbleBoundingClientRect(key_a, orig);
    const auto rect_b = prism::privacy::FarbleBoundingClientRect(key_b, orig);
    const auto rect_other = prism::privacy::FarbleBoundingClientRect(key_other, orig);

    const bool deterministic = (rect_a == rect_b);
    const bool perturbed = !(rect_a == orig);
    const bool distinct_diverges = !(rect_a == rect_other);
    const bool invariants_ok =
        prism::privacy::VerifyDomRectInvariants(orig, rect_a) &&
        prism::privacy::VerifyDomRectInvariants(orig, rect_other);

    return (deterministic && perturbed && distinct_diverges && invariants_ok) ? 1 : 0;
  } catch (...) {
    return PRISM_ERR_INTERNAL;
  }
}

int32_t prism_webrtc_check_policy(const char* policy_name) {
  std::string_view policy_sv;
  if (!ValidateBoundedCString(policy_name, &policy_sv)) {
    return PRISM_ERR_INVALID_ARG;
  }
  try {
    const std::string normalized = ToLowerAscii(policy_sv);
    if (normalized != "disable_non_proxied_udp" && normalized != "proxy_only") {
      return 0;
    }

    prism::webrtc_sdp::WebRtcSdpConfig cfg{};
    cfg.enabled = true;
    cfg.host_mode = prism::webrtc_sdp::HostRewriteMode::kDropHost;
    cfg.proxy_exit_ipv4 = "198.51.100.77";
    cfg.drop_unmatched_ipv6_srflx = true;
    cfg.drop_unmatched_ipv4_srflx = true;
    cfg.sanitize_raddr = true;
    cfg.strip_network_id = true;
    cfg.strip_network_cost = true;
    cfg.rewrite_sdp_connection_lines = true;

    constexpr std::string_view kSampleSdp =
        "v=0\r\n"
        "o=- 4611731400430051336 2 IN IP4 192.168.1.42\r\n"
        "c=IN IP4 192.168.1.42\r\n"
        "a=candidate:1 1 udp 2122260223 192.168.1.42 54321 typ host network-id 1\r\n"
        "a=candidate:2 1 udp 1686052607 203.0.113.10 54322 typ srflx raddr 192.168.1.42 rport 54321\r\n";

    prism::webrtc_sdp::RewriteStats stats{};
    const std::string sanitized = prism::webrtc_sdp::RewriteSdp(kSampleSdp, cfg, &stats);

    const bool no_local_leak = (sanitized.find("192.168.1.42") == std::string::npos);
    const bool no_real_public_leak = (sanitized.find("203.0.113.10") == std::string::npos);
    const bool proxy_exit_present = (sanitized.find("198.51.100.77") != std::string::npos);
    const bool stats_ok =
        stats.candidates_seen == 2u &&
        stats.candidates_dropped >= 1u &&
        stats.candidates_rewritten >= 1u &&
        stats.raddr_sanitized >= 1u;

    return (no_local_leak && no_real_public_leak && proxy_exit_present && stats_ok) ? 1 : 0;
  } catch (...) {
    return PRISM_ERR_INTERNAL;
  }
}

int32_t prism_timezone_validate_iana(const char* tz_name) {
  std::string_view tz_sv;
  if (!ValidateBoundedCString(tz_name, &tz_sv)) {
    return PRISM_ERR_INVALID_ARG;
  }
  try {
    const auto entry = prism::timezone::FindTimezone(tz_sv);
    if (!entry.has_value()) {
      return 0;
    }
    const auto js_offset = prism::timezone::GetJsTimezoneOffsetMinutes(
        entry->iana_id, prism::timezone::kYear2026StartUtc);
    if (!js_offset.has_value()) {
      return 0;
    }
    const auto parity = prism::timezone::VerifyTimezoneParity(
        entry->iana_id, entry->iana_id, *js_offset, prism::timezone::kYear2026StartUtc);
    return parity.ok() ? 1 : 0;
  } catch (...) {
    return PRISM_ERR_INTERNAL;
  }
}

int32_t prism_screen_validate_geometry(int32_t width, int32_t height, double dpr) {
  if (!std::isfinite(dpr) || dpr <= 0.0 || width <= 0 || height <= 0) {
    return PRISM_ERR_INVALID_ARG;
  }
  try {
    if (width < 320 || width > 7680 || height < 480 || height > 4320 ||
        dpr < 1.0 || dpr > 4.0) {
      return 0;
    }

    prism::screen::ScreenViewportMetrics m{};
    m.is_mobile = false;
    m.width = width;
    m.height = height;
    m.avail_width = width;
    m.avail_height = height - 48;
    m.avail_left = 0;
    m.avail_top = 0;
    m.color_depth = 24;
    m.pixel_depth = 24;
    m.outer_width = m.avail_width;
    m.outer_height = m.avail_height;
    m.inner_width = m.outer_width;
    m.inner_height = m.outer_height - 88;
    m.visual_viewport_width = static_cast<double>(m.inner_width);
    m.visual_viewport_height = static_cast<double>(m.inner_height);
    m.visual_viewport_scale = 1.0;
    m.device_pixel_ratio = dpr;
    m.physical_width = static_cast<std::int32_t>(std::llround(static_cast<double>(width) * dpr));
    m.physical_height = static_cast<std::int32_t>(std::llround(static_cast<double>(height) * dpr));
    m.pointer = prism::screen::PointerType::kFine;
    m.any_pointer = prism::screen::PointerType::kFine;
    m.hover = prism::screen::HoverCapability::kHover;
    m.any_hover = prism::screen::HoverCapability::kHover;

    const auto report = prism::screen::VerifyScreenCoherence(m);
    return report.coherent ? 1 : 0;
  } catch (...) {
    return PRISM_ERR_INTERNAL;
  }
}

int32_t prism_webgl_validate_pair(const char* os_family, const char* renderer) {
  std::string_view os_sv, renderer_sv;
  if (!ValidateBoundedCString(os_family, &os_sv) ||
      !ValidateBoundedCString(renderer, &renderer_sv)) {
    return PRISM_ERR_INVALID_ARG;
  }
  try {
    const std::string os_lower = ToLowerAscii(os_sv);
    const std::string rend_lower = ToLowerAscii(renderer_sv);

    prism::webgl::TargetOs target_os = prism::webgl::TargetOs::kWindows;
    prism::webgl::GpuPreset preset = prism::webgl::GpuPreset::kNvidiaRtx4070;
    if (os_lower == "windows") {
      target_os = prism::webgl::TargetOs::kWindows;
      preset = prism::webgl::GpuPreset::kNvidiaRtx4070;
    } else if (os_lower == "macos") {
      target_os = prism::webgl::TargetOs::kMacOs;
      preset = prism::webgl::GpuPreset::kAppleM3;
    } else if (os_lower == "linux") {
      target_os = prism::webgl::TargetOs::kLinux;
      preset = prism::webgl::GpuPreset::kNvidiaRtx4070;
    } else if (os_lower == "android") {
      target_os = prism::webgl::TargetOs::kAndroid;
      preset = prism::webgl::GpuPreset::kQualcommAdreno750;
    } else {
      return 0;
    }

    auto profile = prism::webgl::SynthesizeWebGlProfile(target_os, preset);
    if (!profile.has_value()) {
      return 0;
    }
    profile->unmasked_renderer_webgl = std::string(renderer_sv);
    const auto engine_check = prism::webgl::VerifyWebGlCoherence(target_os, *profile);
    if (!engine_check.ok) {
      return 0;
    }

    const bool has_metal =
        ContainsToken(rend_lower, "metal") ||
        ContainsToken(rend_lower, "apple m") ||
        ContainsToken(rend_lower, "apple gpu");
    const bool has_d3d =
        ContainsToken(rend_lower, "direct3d") ||
        ContainsToken(rend_lower, "d3d11") ||
        ContainsToken(rend_lower, "d3d12") ||
        ContainsToken(rend_lower, "d3d9");
    const bool has_mobile_gpu =
        ContainsToken(rend_lower, "adreno") ||
        ContainsToken(rend_lower, "mali") ||
        ContainsToken(rend_lower, "powervr") ||
        ContainsToken(rend_lower, "xclipse");
    const bool has_mesa =
        ContainsToken(rend_lower, "mesa") ||
        ContainsToken(rend_lower, "radeonsi");

    if (target_os == prism::webgl::TargetOs::kWindows) {
      return (!has_metal && !has_mobile_gpu && !has_mesa) ? 1 : 0;
    }
    if (target_os == prism::webgl::TargetOs::kMacOs) {
      return (!has_d3d && !has_mobile_gpu && !has_mesa) ? 1 : 0;
    }
    if (target_os == prism::webgl::TargetOs::kLinux) {
      return (!has_d3d && !has_metal && !has_mobile_gpu) ? 1 : 0;
    }
    const bool android_expected =
        has_mobile_gpu ||
        ContainsToken(rend_lower, "vulkan") ||
        ContainsToken(rend_lower, "opengl") ||
        ContainsToken(rend_lower, "gles");
    return (android_expected && !has_d3d && !has_metal) ? 1 : 0;
  } catch (...) {
    return PRISM_ERR_INTERNAL;
  }
}

int32_t prism_ua_validate_coherence(const char* os_family, const char* user_agent) {
  std::string_view os_sv, ua_sv;
  if (!ValidateBoundedCString(os_family, &os_sv) ||
      !ValidateBoundedCString(user_agent, &ua_sv)) {
    return PRISM_ERR_INVALID_ARG;
  }
  try {
    const std::string os_lower = ToLowerAscii(os_sv);
    const std::string ua_lower = ToLowerAscii(ua_sv);

    prism::ua::PrismProfileConfig cfg{};
    if (os_lower == "windows") {
      cfg.platform = "Windows";
      cfg.platform_version = "19.0.0";
      cfg.mobile = false;
    } else if (os_lower == "macos") {
      cfg.platform = "macOS";
      cfg.platform_version = "15.2.0";
      cfg.architecture = "arm";
      cfg.mobile = false;
    } else if (os_lower == "linux") {
      cfg.platform = "Linux";
      cfg.platform_version = "6.8.0";
      cfg.mobile = false;
    } else if (os_lower == "android") {
      cfg.platform = "Android";
      cfg.platform_version = "15.0.0";
      cfg.architecture = "arm";
      cfg.model = "Pixel 9";
      cfg.mobile = true;
    } else {
      return 0;
    }

    const auto meta = prism::ua::BuildUserAgentMetadata(cfg);
    const auto headers = prism::ua::BuildHttpClientHintHeaders(meta);
    const auto js_snap = prism::ua::BuildNavigatorUADataSnapshot(meta);
    if (!prism::ua::VerifyHttpJsParity(meta, headers, js_snap)) {
      return 0;
    }

    const bool has_windows =
        ContainsToken(ua_lower, "windows nt") ||
        ContainsToken(ua_lower, "win64") ||
        ContainsToken(ua_lower, "win32") ||
        ContainsToken(ua_lower, "wow64");
    const bool has_macos =
        ContainsToken(ua_lower, "macintosh") ||
        ContainsToken(ua_lower, "mac os x");
    const bool has_android = ContainsToken(ua_lower, "android");
    const bool has_linux =
        ContainsToken(ua_lower, "linux") ||
        ContainsToken(ua_lower, "x11");

    if (os_lower == "windows") {
      return (has_windows && !has_macos && !has_android && !has_linux) ? 1 : 0;
    }
    if (os_lower == "macos") {
      return (has_macos && !has_windows && !has_android && !has_linux) ? 1 : 0;
    }
    if (os_lower == "linux") {
      return (has_linux && !has_android && !has_windows && !has_macos) ? 1 : 0;
    }
    return (has_android && !has_windows && !has_macos) ? 1 : 0;
  } catch (...) {
    return PRISM_ERR_INTERNAL;
  }
}

int32_t prism_storage_validate_quota_tier(int32_t device_memory_gb,
                                          uint64_t quota_bytes) {
  if (device_memory_gb <= 0) {
    return PRISM_ERR_INVALID_ARG;
  }
  constexpr int32_t kMinMemoryGb = 4;
  constexpr int32_t kMaxMemoryGb = 128;
  constexpr uint64_t kMinQuotaBytes = 268435456ULL;
  constexpr uint64_t kMaxQuotaBytes = 274877906944ULL;
  if (device_memory_gb >= kMinMemoryGb &&
      device_memory_gb <= kMaxMemoryGb &&
      quota_bytes >= kMinQuotaBytes &&
      quota_bytes <= kMaxQuotaBytes) {
    return 1;
  }
  return 0;
}

int32_t prism_timing_clamp_microseconds(double raw_ms, double* out_clamped_ms) {
  if (out_clamped_ms == nullptr || !std::isfinite(raw_ms) || raw_ms < 0.0) {
    return PRISM_ERR_INVALID_ARG;
  }
  const double clamped = std::floor(raw_ms * 10.0) / 10.0;
  if (!std::isfinite(clamped)) {
    return PRISM_ERR_INVALID_ARG;
  }
  *out_clamped_ms = clamped;
  return 1;
}

int32_t prism_webgpu_validate_shader_tier(const char* gpu_vendor,
                                          int32_t subgroup_size) {
  std::string_view vendor_sv;
  if (!ValidateBoundedCString(gpu_vendor, &vendor_sv) || subgroup_size <= 0) {
    return PRISM_ERR_INVALID_ARG;
  }
  try {
    const auto result = prism::webgpu_wgsl::VerifyShaderSubgroupCoherence(
        vendor_sv, static_cast<uint32_t>(subgroup_size));
    return (result.coherent &&
            result.f32_tier != prism::webgpu_wgsl::F32DeterminismTier::kUnconstrained)
               ? 1
               : 0;
  } catch (...) {
    return PRISM_ERR_INTERNAL;
  }
}

int32_t prism_intl_validate_locale_coherence(const char* locale_tag,
                                             const char* timezone_iana) {
  std::string_view locale_sv, tz_sv;
  if (!ValidateBoundedCString(locale_tag, &locale_sv) ||
      !ValidateBoundedCString(timezone_iana, &tz_sv)) {
    return PRISM_ERR_INVALID_ARG;
  }
  try {
    return prism::intl::VerifyLocaleTimezoneCoherence(std::string(locale_sv), std::string(tz_sv)) ? 1 : 0;
  } catch (...) {
    return PRISM_ERR_INTERNAL;
  }
}


int32_t prism_screen_quantize_letterbox(int32_t raw_width,
                                        int32_t raw_height,
                                        int32_t* out_width,
                                        int32_t* out_height) {
  if (out_width == nullptr || out_height == nullptr ||
      raw_width <= 0 || raw_height <= 0) {
    return PRISM_ERR_INVALID_ARG;
  }
  constexpr int32_t kLetterboxStepW = 200;
  constexpr int32_t kLetterboxStepH = 100;
  *out_width = std::max<int32_t>(
      kLetterboxStepW, (raw_width / kLetterboxStepW) * kLetterboxStepW);
  *out_height = std::max<int32_t>(
      kLetterboxStepH, (raw_height / kLetterboxStepH) * kLetterboxStepH);
  return 1;
}

int32_t prism_webrtc_validate_sctp_profile(int32_t max_message_size,
                                           int32_t max_channels) {
  if (max_message_size <= 0 || max_channels <= 0) {
    return PRISM_ERR_INVALID_ARG;
  }
  try {
    return prism::webrtc_codec::VerifySctpDataChannelCoherence(
               max_message_size, max_channels)
               ? 1
               : 0;
  } catch (...) {
    return PRISM_ERR_INTERNAL;
  }
}

int32_t prism_tls_verify_ticket_partition(const char* profile_a,
                                          const char* top_site_a,
                                          const char* profile_b,
                                          const char* top_site_b) {
  std::string_view pa, sa, pb, sb;
  if (!ValidateBoundedCString(profile_a, &pa) ||
      !ValidateBoundedCString(top_site_a, &sa) ||
      !ValidateBoundedCString(profile_b, &pb) ||
      !ValidateBoundedCString(top_site_b, &sb)) {
    return PRISM_ERR_INVALID_ARG;
  }
  try {
    return prism::tls::VerifyTlsSessionTicketPartition(
               std::string(pa), std::string(sa), std::string(pb), std::string(sb))
               ? 1
               : 0;
  } catch (...) {
    return PRISM_ERR_INTERNAL;
  }
}

int32_t prism_webtransport_clamp_mtu(int32_t raw_mtu,
                                     int32_t* out_clamped_mtu) {
  if (out_clamped_mtu == nullptr || raw_mtu <= 0) {
    return PRISM_ERR_INVALID_ARG;
  }
  constexpr int32_t kMinQuicMtu = 1200;
  constexpr int32_t kMaxQuicMtu = 1452;
  *out_clamped_mtu = std::clamp<int32_t>(raw_mtu, kMinQuicMtu, kMaxQuicMtu);
  return 1;
}

int32_t prism_storage_verify_broadcast_scope(const char* profile_a,
                                             const char* top_site_a,
                                             const char* profile_b,
                                             const char* top_site_b) {
  std::string_view pa, sa, pb, sb;
  if (!ValidateBoundedCString(profile_a, &pa) ||
      !ValidateBoundedCString(top_site_a, &sa) ||
      !ValidateBoundedCString(profile_b, &pb) ||
      !ValidateBoundedCString(top_site_b, &sb)) {
    return PRISM_ERR_INVALID_ARG;
  }
  try {
    return prism::storage_quota::VerifyBroadcastChannelFpiScope(
               std::string(pa), std::string(sa), std::string(pb), std::string(sb))
               ? 1
               : 0;
  } catch (...) {
    return PRISM_ERR_INTERNAL;
  }
}

int32_t prism_canvas_validate_color_space(const char* os_family,
                                          const char* color_space) {
  std::string_view os_sv, cs_sv;
  if (!ValidateBoundedCString(os_family, &os_sv) ||
      !ValidateBoundedCString(color_space, &cs_sv)) {
    return PRISM_ERR_INVALID_ARG;
  }
  try {
    const std::string os_lower = ToLowerAscii(os_sv);
    const std::string cs_lower = ToLowerAscii(cs_sv);
    const bool coherent =
        prism::canvas::VerifyCanvasColorSpaceCoherence(os_lower, cs_lower) ||
        (os_lower == "ios" && cs_lower == "display-p3");
    return coherent ? 1 : 0;
  } catch (...) {
    return PRISM_ERR_INTERNAL;
  }
}

int32_t prism_pointer_lock_coarsen_delta(double raw_dx,
                                         double raw_dy,
                                         double* out_dx,
                                         double* out_dy) {
  if (out_dx == nullptr || out_dy == nullptr ||
      !std::isfinite(raw_dx) || !std::isfinite(raw_dy)) {
    return PRISM_ERR_INVALID_ARG;
  }
  return prism::cursor_biometrics::CoarsenPointerLockDelta(
             raw_dx, raw_dy, out_dx, out_dy)
             ? 1
             : PRISM_ERR_INVALID_ARG;
}

int32_t prism_tls_validate_alpn_order(const char* alpn_csv) {
  std::string_view sv;
  if (!ValidateBoundedCString(alpn_csv, &sv)) {
    return PRISM_ERR_INVALID_ARG;
  }
  int prev_rank = 4;  // Strictly greater than max valid rank (h3 = 3).
  std::size_t token_count = 0;
  std::size_t pos = 0;

  while (true) {
    const std::size_t comma = sv.find(',', pos);
    std::string_view token = (comma == std::string_view::npos)
                                 ? sv.substr(pos)
                                 : sv.substr(pos, comma - pos);
    while (!token.empty() && (token.front() == ' ' || token.front() == '\t')) {
      token.remove_prefix(1);
    }
    while (!token.empty() && (token.back() == ' ' || token.back() == '\t')) {
      token.remove_suffix(1);
    }
    if (token.empty()) {
      return 0;
    }

    int rank = 0;
    if (token == "h3") {
      rank = 3;
    } else if (token == "h2") {
      rank = 2;
    } else if (token == "http/1.1") {
      rank = 1;
    } else {
      return 0;
    }

    if (rank >= prev_rank) {
      return 0;
    }
    prev_rank = rank;
    ++token_count;

    if (comma == std::string_view::npos) {
      break;
    }
    pos = comma + 1;
  }

  return token_count > 0 ? 1 : 0;
}

int32_t prism_wasm_clamp_max_memory_pages(int32_t requested_pages,
                                          int32_t device_memory_gb,
                                          int32_t* out_clamped_pages) {
  if (out_clamped_pages == nullptr || requested_pages <= 0 || device_memory_gb <= 0) {
    return PRISM_ERR_INVALID_ARG;
  }
  *out_clamped_pages =
      prism::wasm_simd::ClampWasmMaxMemoryPages(requested_pages, device_memory_gb);
  return PRISM_OK;
}

int32_t prism_fonts_verify_bundled_visibility(const char* os_family,
                                              const char* font_family) {
  std::string_view os_sv, font_sv;
  if (!ValidateBoundedCString(os_family, &os_sv) ||
      !ValidateBoundedCString(font_family, &font_sv)) {
    return PRISM_ERR_INVALID_ARG;
  }
  try {
    return prism::fonts::IsFontAllowedInOsBundle(std::string(os_sv), std::string(font_sv)) ? 1 : 0;
  } catch (...) {
    return PRISM_ERR_INTERNAL;
  }
}

int32_t prism_timing_coarsen_intersection_ms(double raw_ms, double* out_ms) {
  if (out_ms == nullptr || !std::isfinite(raw_ms) || raw_ms < 0.0) {
    return PRISM_ERR_INVALID_ARG;
  }
  *out_ms = prism::timing::CoarsenIntersectionObserverTimeMs(raw_ms);
  return PRISM_OK;
}

int32_t prism_http2_validate_settings_order(const char* settings_csv) {
  std::string_view sv;
  if (!ValidateBoundedCString(settings_csv, &sv)) {
    return PRISM_ERR_INVALID_ARG;
  }
  int prev_id = 0;
  std::size_t token_count = 0;
  std::size_t pos = 0;

  while (true) {
    const std::size_t comma = sv.find(',', pos);
    std::string_view token = (comma == std::string_view::npos)
                                 ? sv.substr(pos)
                                 : sv.substr(pos, comma - pos);
    while (!token.empty() && (token.front() == ' ' || token.front() == '\t')) {
      token.remove_prefix(1);
    }
    while (!token.empty() && (token.back() == ' ' || token.back() == '\t')) {
      token.remove_suffix(1);
    }
    if (token.size() != 1 || token[0] < '1' || token[0] > '6') {
      return 0;
    }

    const int id = static_cast<int>(token[0] - '0');
    if (id <= prev_id) {
      return 0;
    }
    prev_id = id;
    ++token_count;

    if (comma == std::string_view::npos) {
      break;
    }
    pos = comma + 1;
  }

  return token_count > 0 ? 1 : 0;
}

int32_t prism_screen_quantize_resize_box(double raw_px, double* out_px) {
  if (out_px == nullptr || !std::isfinite(raw_px) || raw_px < 0.0) {
    return PRISM_ERR_INVALID_ARG;
  }
  *out_px = prism::screen::QuantizeResizeObserverBoxPx(raw_px);
  return PRISM_OK;
}

int32_t prism_tls_validate_key_share_groups(const char* groups_csv) {
  std::string_view sv;
  if (!ValidateBoundedCString(groups_csv, &sv)) {
    return PRISM_ERR_INVALID_ARG;
  }
  try {
    constexpr uint16_t kGroupSecp256r1 = 0x0017u;
    constexpr uint16_t kGroupSecp384r1 = 0x0018u;
    constexpr uint16_t kGroupX25519 = 0x001du;
    constexpr uint16_t kGroupX25519MlKem768 = 0x11ecu;
    std::vector<uint16_t> parsed;
    std::size_t pos = 0;

    while (true) {
      const std::size_t comma = sv.find(',', pos);
      std::string_view token = (comma == std::string_view::npos)
                                   ? sv.substr(pos)
                                   : sv.substr(pos, comma - pos);
      while (!token.empty() && (token.front() == ' ' || token.front() == '\t')) {
        token.remove_prefix(1);
      }
      while (!token.empty() && (token.back() == ' ' || token.back() == '\t')) {
        token.remove_suffix(1);
      }
      if (token.empty()) {
        return 0;
      }

      std::string normalized;
      normalized.reserve(token.size());
      for (char ch : token) {
        const auto uch = static_cast<unsigned char>(ch);
        if (!std::isalnum(uch)) {
          return 0;
        }
        normalized.push_back(static_cast<char>(std::tolower(uch)));
      }

      uint16_t group_id = 0u;
      if (normalized == "x25519mlkem768") {
        group_id = kGroupX25519MlKem768;
      } else if (normalized == "x25519") {
        group_id = kGroupX25519;
      } else if (normalized == "secp256r1") {
        group_id = kGroupSecp256r1;
      } else if (normalized == "secp384r1") {
        group_id = kGroupSecp384r1;
      } else {
        return 0;
      }

      if (std::find(parsed.begin(), parsed.end(), group_id) != parsed.end()) {
        return 0;
      }
      parsed.push_back(group_id);

      if (comma == std::string_view::npos) {
        break;
      }
      pos = comma + 1;
    }

    const bool is_canonical =
        (parsed.size() == 2u && parsed[0] == kGroupX25519MlKem768 &&
         parsed[1] == kGroupX25519) ||
        (parsed.size() == 2u && parsed[0] == kGroupX25519 &&
         parsed[1] == kGroupSecp256r1) ||
        (parsed.size() == 3u && parsed[0] == kGroupX25519 &&
         parsed[1] == kGroupSecp256r1 && parsed[2] == kGroupSecp384r1) ||
        (parsed.size() == 1u && parsed[0] == kGroupX25519);
    return is_canonical ? 1 : 0;
  } catch (...) {
    return PRISM_ERR_INTERNAL;
  }
}

int32_t prism_timing_clamp_event_duration_ms(double raw_ms, double* out_ms) {
  if (out_ms == nullptr || !std::isfinite(raw_ms) || raw_ms < 0.0) {
    return PRISM_ERR_INVALID_ARG;
  }
  *out_ms = prism::math::ClampEventTimingDurationMs(raw_ms);
  return PRISM_OK;
}

int32_t prism_tls_validate_sigalgs_order(const char* sigalgs_csv) {
  std::string_view sv;
  if (!ValidateBoundedCString(sigalgs_csv, &sv)) {
    return PRISM_ERR_INVALID_ARG;
  }
  try {
    int prev_rank = -1;
    std::size_t token_count = 0;
    std::size_t pos = 0;

    while (true) {
      const std::size_t comma = sv.find(',', pos);
      std::string_view token = (comma == std::string_view::npos)
                                   ? sv.substr(pos)
                                   : sv.substr(pos, comma - pos);
      while (!token.empty() && (token.front() == ' ' || token.front() == '\t')) {
        token.remove_prefix(1);
      }
      while (!token.empty() && (token.back() == ' ' || token.back() == '\t')) {
        token.remove_suffix(1);
      }
      if (token.empty()) {
        return 0;
      }

      const std::string normalized = ToLowerAscii(token);
      int rank = -1;
      if (normalized == "ecdsa_secp256r1_sha256") {
        rank = 0;
      } else if (normalized == "rsa_pss_rsae_sha256") {
        rank = 1;
      } else if (normalized == "rsa_pkcs1_sha256") {
        rank = 2;
      } else if (normalized == "ecdsa_secp384r1_sha384") {
        rank = 3;
      } else if (normalized == "rsa_pss_rsae_sha384") {
        rank = 4;
      } else if (normalized == "rsa_pkcs1_sha384") {
        rank = 5;
      } else if (normalized == "rsa_pss_rsae_sha512") {
        rank = 6;
      } else if (normalized == "rsa_pkcs1_sha512") {
        rank = 7;
      } else {
        return 0;
      }

      if (rank <= prev_rank) {
        return 0;
      }
      prev_rank = rank;
      ++token_count;

      if (comma == std::string_view::npos) {
        break;
      }
      pos = comma + 1;
    }

    return token_count > 0 ? 1 : 0;
  } catch (...) {
    return PRISM_ERR_INTERNAL;
  }
}

int32_t prism_timing_coarsen_loaf_ms(double raw_ms, double* out_ms) {
  if (out_ms == nullptr || !std::isfinite(raw_ms) || raw_ms < 0.0) {
    return PRISM_ERR_INVALID_ARG;
  }
  *out_ms = prism::timing::CoarsenLoafDurationMs(raw_ms);
  return PRISM_OK;
}

int32_t prism_quic_clamp_datagram_frame_size(int32_t raw_bytes,
                                             int32_t* out_clamped_bytes) {
  if (out_clamped_bytes == nullptr || raw_bytes < 0) {
    return PRISM_ERR_INVALID_ARG;
  }
  constexpr int32_t kMaxQuicDatagramFrameBytes = 1200;
  *out_clamped_bytes = std::min<int32_t>(raw_bytes, kMaxQuicDatagramFrameBytes);
  return PRISM_OK;
}

int32_t prism_svg_quantize_path_length_px(double raw_px, double* out_px) {
  if (out_px == nullptr || !std::isfinite(raw_px) || raw_px < 0.0) {
    return PRISM_ERR_INVALID_ARG;
  }
  *out_px = prism::privacy::QuantizeSvgPathLengthPx(raw_px);
  return PRISM_OK;
}

int32_t prism_tls_clamp_record_size_limit(uint32_t raw_bytes,
                                          uint32_t* out_bytes) {
  if (out_bytes == nullptr) {
    return PRISM_ERR_INVALID_ARG;
  }
  constexpr uint32_t kMinRecordSizeLimitBytes = 64u;
  constexpr uint32_t kMaxRecordSizeLimitBytes = 16385u;
  *out_bytes = std::clamp<uint32_t>(
      raw_bytes, kMinRecordSizeLimitBytes, kMaxRecordSizeLimitBytes);
  return PRISM_OK;
}

int32_t prism_webrtc_coarsen_ice_rtt_ms(double raw_ms, double* out_ms) {
  if (out_ms == nullptr || !std::isfinite(raw_ms) || raw_ms < 0.0) {
    return PRISM_ERR_INVALID_ARG;
  }
  *out_ms = prism::webrtc_codec::CoarsenIceCandidatePairRttMs(raw_ms);
  return PRISM_OK;
}

int32_t prism_tls_validate_cert_compression_algs(const char* algs_csv) {
  std::string_view sv;
  if (!ValidateBoundedCString(algs_csv, &sv)) {
    return PRISM_ERR_INVALID_ARG;
  }
  try {
    uint8_t seen_mask = 0u;
    std::size_t token_count = 0u;
    std::size_t pos = 0u;

    while (true) {
      const std::size_t comma = sv.find(',', pos);
      std::string_view token = (comma == std::string_view::npos)
                                   ? sv.substr(pos)
                                   : sv.substr(pos, comma - pos);
      while (!token.empty() && (token.front() == ' ' || token.front() == '\t')) {
        token.remove_prefix(1);
      }
      while (!token.empty() && (token.back() == ' ' || token.back() == '\t')) {
        token.remove_suffix(1);
      }
      if (token.empty()) {
        return 0;
      }

      const std::string normalized = ToLowerAscii(token);
      uint8_t bit = 0u;
      if (normalized == "brotli") {
        bit = 1u << 0;
      } else if (normalized == "zlib") {
        bit = 1u << 1;
      } else if (normalized == "zstd") {
        bit = 1u << 2;
      } else {
        return 0;
      }

      if ((seen_mask & bit) != 0u) {
        return 0;
      }
      seen_mask = static_cast<uint8_t>(seen_mask | bit);
      ++token_count;

      if (comma == std::string_view::npos) {
        break;
      }
      pos = comma + 1;
    }

    return token_count > 0u ? 1 : 0;
  } catch (...) {
    return PRISM_ERR_INTERNAL;
  }
}

int32_t prism_webaudio_clamp_fft_bin_db(float raw_db, float* out_db) {
  if (out_db == nullptr || !std::isfinite(raw_db)) {
    return PRISM_ERR_INVALID_ARG;
  }
  constexpr float kMinFftDb = -100.0f;
  constexpr float kMaxFftDb = -30.0f;
  const float clamped = std::clamp(raw_db, kMinFftDb, kMaxFftDb);
  *out_db = std::round(clamped * 2.0f) * 0.5f;
  return PRISM_OK;
}

int32_t prism_quic_validate_transport_params_order(const char* params_csv) {
  std::string_view sv;
  if (!ValidateBoundedCString(params_csv, &sv)) {
    return PRISM_ERR_INVALID_ARG;
  }
  try {
    uint16_t seen_mask = 0u;
    std::size_t token_count = 0u;
    std::size_t pos = 0u;

    while (true) {
      const std::size_t comma = sv.find(',', pos);
      std::string_view token = (comma == std::string_view::npos)
                                   ? sv.substr(pos)
                                   : sv.substr(pos, comma - pos);
      while (!token.empty() && (token.front() == ' ' || token.front() == '\t')) {
        token.remove_prefix(1u);
      }
      while (!token.empty() && (token.back() == ' ' || token.back() == '\t')) {
        token.remove_suffix(1u);
      }
      if (token.empty()) {
        return 0;
      }

      const std::string normalized = ToLowerAscii(token);
      uint16_t bit = 0u;
      if (normalized == "initial_max_data") {
        bit = static_cast<uint16_t>(1u << 0);
      } else if (normalized == "initial_max_stream_data_bidi_local") {
        bit = static_cast<uint16_t>(1u << 1);
      } else if (normalized == "initial_max_stream_data_bidi_remote") {
        bit = static_cast<uint16_t>(1u << 2);
      } else if (normalized == "initial_max_stream_data_uni") {
        bit = static_cast<uint16_t>(1u << 3);
      } else if (normalized == "initial_max_streams_bidi") {
        bit = static_cast<uint16_t>(1u << 4);
      } else if (normalized == "initial_max_streams_uni") {
        bit = static_cast<uint16_t>(1u << 5);
      } else if (normalized == "max_idle_timeout") {
        bit = static_cast<uint16_t>(1u << 6);
      } else if (normalized == "max_udp_payload_size") {
        bit = static_cast<uint16_t>(1u << 7);
      } else if (normalized == "active_connection_id_limit") {
        bit = static_cast<uint16_t>(1u << 8);
      } else if (normalized == "max_datagram_frame_size") {
        bit = static_cast<uint16_t>(1u << 9);
      } else {
        return 0;
      }

      if ((seen_mask & bit) != 0u) {
        return 0;
      }
      seen_mask = static_cast<uint16_t>(seen_mask | bit);
      ++token_count;

      if (comma == std::string_view::npos) {
        break;
      }
      pos = comma + 1u;
    }

    return token_count > 0u ? 1 : 0;
  } catch (...) {
    return PRISM_ERR_INTERNAL;
  }
}

int32_t prism_canvas_clamp_text_metrics_px(double raw_px, double* out_px) {
  if (out_px == nullptr || !std::isfinite(raw_px)) {
    return PRISM_ERR_INVALID_ARG;
  }
  constexpr double kMinTextMetricsPx = -65536.0;
  constexpr double kMaxTextMetricsPx = 65536.0;
  const double clamped = std::clamp(raw_px, kMinTextMetricsPx, kMaxTextMetricsPx);
  const double quantized = std::round(clamped * 4.0) * 0.25;
  *out_px = (quantized == 0.0) ? 0.0 : quantized;
  return PRISM_OK;
}

int32_t prism_http3_validate_qpack_table_cap(uint32_t raw_cap,
                                             uint32_t* out_cap) {
  if (out_cap == nullptr) {
    return PRISM_ERR_INVALID_ARG;
  }
  constexpr uint32_t kCanonicalQpackMidTierBytes = 4096u;
  constexpr uint32_t kCanonicalQpackMaxTierBytes = 16384u;
  if (raw_cap == 0u) {
    *out_cap = 0u;
  } else if (raw_cap <= kCanonicalQpackMidTierBytes) {
    *out_cap = kCanonicalQpackMidTierBytes;
  } else {
    *out_cap = kCanonicalQpackMaxTierBytes;
  }
  return PRISM_OK;
}

int32_t prism_webgl2_clamp_uniform_vectors(uint32_t raw_limit,
                                           uint32_t tier_max,
                                           uint32_t* out_limit) {
  if (out_limit == nullptr) {
    return PRISM_ERR_INVALID_ARG;
  }
  constexpr uint32_t kBuckets[4] = {256u, 512u, 1024u, 4096u};
  const uint32_t effective_limit = std::min(raw_limit, tier_max);
  uint32_t selected = kBuckets[0];
  for (const uint32_t bucket : kBuckets) {
    if (effective_limit >= bucket) {
      selected = bucket;
    } else {
      break;
    }
  }
  *out_limit = selected;
  return PRISM_OK;
}

int32_t prism_storage_quantize_quota_mb(uint32_t raw_mb, uint32_t* out_mb) {
  if (out_mb == nullptr) {
    return PRISM_ERR_INVALID_ARG;
  }
  *out_mb = prism::storage_quota::QuantizeQuotaEstimateMb(raw_mb);
  return PRISM_OK;
}

int32_t prism_webgpu_clamp_workgroup_storage_bytes(uint32_t raw_bytes,
                                                   uint32_t tier_max_bytes,
                                                   uint32_t* out_bytes) {
  if (out_bytes == nullptr) {
    return PRISM_ERR_INVALID_ARG;
  }
  constexpr uint32_t kBuckets[4] = {16384u, 32768u, 49152u, 65536u};
  const uint32_t effective_bytes = std::min(raw_bytes, tier_max_bytes);
  uint32_t selected = kBuckets[0];
  for (const uint32_t bucket : kBuckets) {
    if (effective_bytes >= bucket) {
      selected = bucket;
    } else {
      break;
    }
  }
  *out_bytes = selected;
  return PRISM_OK;
}

int32_t prism_ua_clamp_hardware_concurrency(uint32_t raw_cores,
                                            uint32_t* out_cores) {
  if (out_cores == nullptr) {
    return PRISM_ERR_INVALID_ARG;
  }
  *out_cores = prism::ua::ClampHardwareConcurrencyTier(raw_cores);
  return PRISM_OK;
}

int32_t prism_webgpu_clamp_storage_buffer_alignment(
    uint32_t raw_alignment,
    uint32_t tier_min_alignment,
    uint32_t* out_alignment) {
  if (out_alignment == nullptr) {
    return PRISM_ERR_INVALID_ARG;
  }
  *out_alignment = prism::webgpu::ClampStorageBufferOffsetAlignment(
      raw_alignment, tier_min_alignment);
  return PRISM_OK;
}

int32_t prism_fonts_clamp_colr_palette_entries(uint32_t raw_entries,
                                               uint32_t* out_entries) {
  if (out_entries == nullptr) {
    return PRISM_ERR_INVALID_ARG;
  }
  *out_entries = prism::fonts::ClampColrPaletteEntries(raw_entries);
  return PRISM_OK;
}

int32_t prism_webgl2_clamp_max_color_attachments(uint32_t raw_attachments,
                                                 uint32_t* out_attachments) {
  if (out_attachments == nullptr) {
    return PRISM_ERR_INVALID_ARG;
  }
  *out_attachments = prism::webgl2::ClampMaxColorAttachments(raw_attachments);
  return PRISM_OK;
}

int32_t prism_quic_clamp_ack_delay_exponent(uint32_t raw_exponent,
                                            uint32_t* out_exponent) {
  if (out_exponent == nullptr) {
    return PRISM_ERR_INVALID_ARG;
  }
  *out_exponent = prism::tls::ClampQuicAckDelayExponent(raw_exponent);
  return PRISM_OK;
}

int32_t prism_webgpu_clamp_max_bind_groups_plus_vertex_buffers(
    uint32_t raw_limit,
    uint32_t tier_max,
    uint32_t* out_limit) {
  if (out_limit == nullptr) {
    return PRISM_ERR_INVALID_ARG;
  }
  *out_limit = prism::webgpu::ClampMaxBindGroupsPlusVertexBuffers(
      raw_limit, tier_max);
  return PRISM_OK;
}

int32_t prism_webrtc_coarsen_ice_pair_jitter_ms(double raw_ms,
                                                double* out_ms) {
  if (out_ms == nullptr) {
    return PRISM_ERR_INVALID_ARG;
  }
  *out_ms = prism::webrtc::CoarsenIcePairJitterMs(raw_ms);
  return PRISM_OK;
}

int32_t prism_webgpu_clamp_sampler_max_anisotropy(uint32_t raw_anisotropy,
                                                  uint32_t tier_max,
                                                  uint32_t* out_anisotropy) {
  if (out_anisotropy == nullptr) {
    return PRISM_ERR_INVALID_ARG;
  }
  *out_anisotropy = prism::webgpu::ClampSamplerMaxAnisotropy(
      raw_anisotropy, tier_max);
  return PRISM_OK;
}

int32_t prism_tls_clamp_key_update_record_cadence(uint64_t raw_records,
                                                  uint64_t* out_records) {
  if (out_records == nullptr) {
    return PRISM_ERR_INVALID_ARG;
  }
  *out_records = prism::tls::ClampKeyUpdateRecordCadence(raw_records);
  return PRISM_OK;
}

int32_t prism_canvas_clamp_shadow_blur_radius_px(double raw_radius_px,
                                                 double* out_radius_px) {
  if (out_radius_px == nullptr) {
    return PRISM_ERR_INVALID_ARG;
  }
  *out_radius_px = prism::canvas::ClampShadowBlurRadiusPx(raw_radius_px);
  return PRISM_OK;
}

int32_t prism_timing_coarsen_element_render_time_ms(double raw_ms,
                                                    double* out_ms) {
  if (out_ms == nullptr) {
    return PRISM_ERR_INVALID_ARG;
  }
  *out_ms = prism::timing::CoarsenElementRenderTimeMs(raw_ms);
  return PRISM_OK;
}

int32_t prism_webgpu_clamp_vertex_buffer_array_stride(uint32_t raw_stride,
                                                      uint32_t tier_max,
                                                      uint32_t* out_stride) {
  if (out_stride == nullptr) {
    return PRISM_ERR_INVALID_ARG;
  }
  *out_stride = prism::webgpu::ClampVertexBufferArrayStride(raw_stride, tier_max);
  return PRISM_OK;
}

int32_t prism_quic_bucket_path_challenge_padding_bytes(uint32_t raw_bytes,
                                                       uint32_t* out_bytes) {
  if (out_bytes == nullptr) {
    return PRISM_ERR_INVALID_ARG;
  }
  *out_bytes = prism::tls::BucketQuicPathChallengePaddingBytes(raw_bytes);
  return PRISM_OK;
}

int32_t prism_webgl2_clamp_max_uniform_block_size_bytes(uint32_t raw_bytes,
                                                        uint32_t tier_max,
                                                        uint32_t* out_bytes) {
  if (out_bytes == nullptr) {
    return PRISM_ERR_INVALID_ARG;
  }
  *out_bytes = prism::webgl2::ClampMaxUniformBlockSizeBytes(raw_bytes, tier_max);
  return PRISM_OK;
}

int32_t prism_wasm_clamp_multi_memory_count(uint32_t raw_count,
                                            uint32_t* out_count) {
  if (out_count == nullptr) {
    return PRISM_ERR_INVALID_ARG;
  }
  *out_count = prism::wasm_simd::ClampMultiMemoryCount(raw_count);
  return PRISM_OK;
}

}  // extern "C"
