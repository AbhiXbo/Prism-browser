// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#include "prism_tls_ja4_profile.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace prism::tls {
namespace {

class SplitMix64 {
 public:
  explicit constexpr SplitMix64(uint64_t seed) noexcept : state_(seed) {}

  [[nodiscard]] constexpr uint64_t Next() noexcept {
    uint64_t z = (state_ += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
  }

  [[nodiscard]] constexpr size_t NextBounded(size_t bound) noexcept {
    if (bound <= 1) {
      return 0;
    }
    return static_cast<size_t>(Next() % static_cast<uint64_t>(bound));
  }

 private:
  uint64_t state_;
};

[[nodiscard]] constexpr uint32_t RotateRight32(uint32_t value,
                                               unsigned int bits) noexcept {
  return std::rotr(value, static_cast<int>(bits & 31u));
}

[[nodiscard]] constexpr bool IsPrime(uint32_t n) noexcept {
  if (n < 2u) {
    return false;
  }
  for (uint32_t d = 2u; d <= n / d; ++d) {
    if (n % d == 0u) {
      return false;
    }
  }
  return true;
}

template <size_t N>
[[nodiscard]] constexpr std::array<uint32_t, N> FirstNPrimes() noexcept {
  std::array<uint32_t, N> primes{};
  size_t found = 0u;
  for (uint32_t candidate = 2u;
       found < N && candidate < std::numeric_limits<uint32_t>::max();
       ++candidate) {
    if (IsPrime(candidate)) {
      primes[found++] = candidate;
    }
  }
  return primes;
}

[[nodiscard]] constexpr uint32_t FractionalRoot32(double root) noexcept {
  if (!(root > 0.0)) {
    return 0u;
  }
  const double frac = root - static_cast<double>(static_cast<uint64_t>(root));
  return static_cast<uint32_t>(frac * 4294967296.0);
}

[[nodiscard]] constexpr double ConstexprSqrt(double x) noexcept {
  if (!(x > 0.0)) {
    return 0.0;
  }
  double g = x;
  for (int i = 0; i < 64; ++i) {
    g = 0.5 * (g + x / g);
  }
  return g;
}

[[nodiscard]] constexpr double ConstexprCbrt(double x) noexcept {
  if (!(x > 0.0)) {
    return 0.0;
  }
  double g = x;
  for (int i = 0; i < 64; ++i) {
    g = (2.0 * g + x / (g * g)) / 3.0;
  }
  return g;
}

[[nodiscard]] constexpr std::array<uint32_t, 8> BuildSha256InitialState()
    noexcept {
  const auto primes = FirstNPrimes<8>();
  std::array<uint32_t, 8> init{};
  for (size_t i = 0; i < 8u; ++i) {
    init[i] = FractionalRoot32(ConstexprSqrt(static_cast<double>(primes[i])));
  }
  return init;
}

[[nodiscard]] constexpr std::array<uint32_t, 64> BuildSha256RoundConstants()
    noexcept {
  const auto primes = FirstNPrimes<64>();
  std::array<uint32_t, 64> k{};
  for (size_t i = 0; i < 64u; ++i) {
    k[i] = FractionalRoot32(ConstexprCbrt(static_cast<double>(primes[i])));
  }
  return k;
}

[[nodiscard]] std::array<uint8_t, 32> ComputeSha256Raw(
    std::span<const uint8_t> data) {
  static constexpr std::array<uint32_t, 64> kRoundConstants =
      BuildSha256RoundConstants();
  std::array<uint32_t, 8> state = BuildSha256InitialState();

  if (data.data() == nullptr && !data.empty()) {
    data = {};
  }
  constexpr size_t kMaxSafeBytes =
      (std::numeric_limits<size_t>::max() - 128u) <
              (std::numeric_limits<uint64_t>::max() / 8ULL)
          ? (std::numeric_limits<size_t>::max() - 128u)
          : static_cast<size_t>(std::numeric_limits<uint64_t>::max() / 8ULL);
  if (data.size() > kMaxSafeBytes) {
    return {};
  }

  const uint64_t bit_len = static_cast<uint64_t>(data.size()) * 8ULL;
  const size_t rem = data.size() % 64u;
  const size_t pad_len = (rem < 56u) ? (56u - rem) : (120u - rem);

  std::vector<uint8_t> padded;
  padded.reserve(data.size() + pad_len + 8u);
  if (!data.empty()) {
    padded.insert(padded.end(), data.begin(), data.end());
  }
  padded.push_back(0x80u);
  padded.insert(padded.end(), pad_len - 1u, 0x00u);
  for (int shift = 56; shift >= 0; shift -= 8) {
    padded.push_back(static_cast<uint8_t>((bit_len >> shift) & 0xffu));
  }

  for (size_t offset = 0; offset + 64u <= padded.size(); offset += 64u) {
    std::array<uint32_t, 64> w{};
    for (size_t i = 0; i < 16u; ++i) {
      const size_t idx = offset + i * 4u;
      w[i] = (static_cast<uint32_t>(padded[idx]) << 24) |
             (static_cast<uint32_t>(padded[idx + 1u]) << 16) |
             (static_cast<uint32_t>(padded[idx + 2u]) << 8) |
             static_cast<uint32_t>(padded[idx + 3u]);
    }
    for (size_t i = 16u; i < 64u; ++i) {
      const uint32_t s0 = RotateRight32(w[i - 15u], 7u) ^
                          RotateRight32(w[i - 15u], 18u) ^ (w[i - 15u] >> 3u);
      const uint32_t s1 = RotateRight32(w[i - 2u], 17u) ^
                          RotateRight32(w[i - 2u], 19u) ^ (w[i - 2u] >> 10u);
      w[i] = w[i - 16u] + s0 + w[i - 7u] + s1;
    }

    uint32_t a = state[0];
    uint32_t b = state[1];
    uint32_t c = state[2];
    uint32_t d = state[3];
    uint32_t e = state[4];
    uint32_t f = state[5];
    uint32_t g = state[6];
    uint32_t h = state[7];

    for (size_t i = 0; i < 64u; ++i) {
      const uint32_t s1 =
          RotateRight32(e, 6u) ^ RotateRight32(e, 11u) ^ RotateRight32(e, 25u);
      const uint32_t ch = (e & f) ^ ((~e) & g);
      const uint32_t temp1 = h + s1 + ch + kRoundConstants[i] + w[i];
      const uint32_t s0 =
          RotateRight32(a, 2u) ^ RotateRight32(a, 13u) ^ RotateRight32(a, 22u);
      const uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
      const uint32_t temp2 = s0 + maj;

      h = g;
      g = f;
      f = e;
      e = d + temp1;
      d = c;
      c = b;
      b = a;
      a = temp1 + temp2;
    }

    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
    state[5] += f;
    state[6] += g;
    state[7] += h;
  }

  std::array<uint8_t, 32> digest{};
  for (size_t i = 0; i < 8u; ++i) {
    digest[i * 4u + 0u] = static_cast<uint8_t>((state[i] >> 24) & 0xffu);
    digest[i * 4u + 1u] = static_cast<uint8_t>((state[i] >> 16) & 0xffu);
    digest[i * 4u + 2u] = static_cast<uint8_t>((state[i] >> 8) & 0xffu);
    digest[i * 4u + 3u] = static_cast<uint8_t>(state[i] & 0xffu);
  }
  return digest;
}

[[nodiscard]] std::string ToHex4(uint16_t value) {
  static constexpr char kHex[] = "0123456789abcdef";
  std::string out(4u, '0');
  out[0] = kHex[(value >> 12) & 0x0fu];
  out[1] = kHex[(value >> 8) & 0x0fu];
  out[2] = kHex[(value >> 4) & 0x0fu];
  out[3] = kHex[value & 0x0fu];
  return out;
}

[[nodiscard]] std::string ToTwoDigitDecimal(size_t count) {
  const size_t clamped = std::min<size_t>(count, 99u);
  std::string out(2u, '0');
  out[0] = static_cast<char>('0' + (clamped / 10u));
  out[1] = static_cast<char>('0' + (clamped % 10u));
  return out;
}

[[nodiscard]] std::string JoinHex4(const std::vector<uint16_t>& values) {
  std::string out;
  if (values.empty()) {
    return out;
  }
  if (values.size() <= (std::numeric_limits<size_t>::max() / 5u)) {
    out.reserve(values.size() * 5u - 1u);
  }
  for (size_t i = 0; i < values.size(); ++i) {
    if (i > 0u) {
      out.push_back(',');
    }
    out.append(ToHex4(values[i]));
  }
  return out;
}

[[nodiscard]] std::string Sha256Prefix12(std::string_view input) {
  if (input.empty() || input.data() == nullptr) {
    return Sha256Hex({}).substr(0u, 12u);
  }
  const std::span<const uint8_t> bytes(
      reinterpret_cast<const uint8_t*>(input.data()), input.size());
  return Sha256Hex(bytes).substr(0u, 12u);
}

[[nodiscard]] char TransportCode(TransportProtocol protocol) noexcept {
  switch (protocol) {
    case TransportProtocol::kTcp:
      return 't';
    case TransportProtocol::kQuic:
      return 'q';
    case TransportProtocol::kDtls:
      return 'd';
  }
  return 't';
}

[[nodiscard]] std::string_view TlsVersionCode(uint16_t version) noexcept {
  switch (version) {
    case kTlsVersion13:
      return "13";
    case kTlsVersion12:
      return "12";
    case kTlsVersion11:
      return "11";
    case kTlsVersion10:
      return "10";
    case 0x0300:
      return "s3";
    case 0x0002:
      return "s2";
    default:
      return "00";
  }
}

[[nodiscard]] uint16_t ResolveEffectiveTlsVersion(
    const TlsClientHelloProfile& tls) noexcept {
  uint16_t highest = 0;
  for (const uint16_t v : tls.supported_versions) {
    if (!IsGreaseValue(v) && v > highest) {
      highest = v;
    }
  }
  return highest != 0 ? highest : tls.legacy_version;
}

[[nodiscard]] std::string FormatAlpnToken(const std::vector<std::string>& alpns) {
  if (alpns.empty() || alpns.front().empty()) {
    return "00";
  }
  const std::string& first = alpns.front();
  auto is_alnum = [](char c) {
    return std::isalnum(static_cast<unsigned char>(c)) != 0;
  };
  if (is_alnum(first.front()) && is_alnum(first.back())) {
    std::string out(2u, '0');
    out[0] = first.front();
    out[1] = first.back();
    return out;
  }
  static constexpr char kHex[] = "0123456789abcdef";
  const uint8_t b0 = static_cast<uint8_t>(first.front());
  const uint8_t b1 = static_cast<uint8_t>(first.back());
  std::string out(2u, '0');
  out[0] = kHex[(b0 >> 4) & 0x0fu];
  out[1] = kHex[b1 & 0x0fu];
  return out;
}

[[nodiscard]] char PseudoHeaderChar(H2PseudoHeader ph) noexcept {
  switch (ph) {
    case H2PseudoHeader::kMethod:
      return 'm';
    case H2PseudoHeader::kAuthority:
      return 'a';
    case H2PseudoHeader::kScheme:
      return 's';
    case H2PseudoHeader::kPath:
      return 'p';
  }
  return 'm';
}

[[nodiscard]] bool ContainsU16(const std::vector<uint16_t>& vec,
                               uint16_t target) noexcept {
  return std::find(vec.begin(), vec.end(), target) != vec.end();
}

void AddIssue(ParityVerificationResult& result,
              std::string code,
              std::string message) {
  result.ok = false;
  result.issues.push_back(ParityIssue{std::move(code), std::move(message)});
}

}  // namespace

std::string Sha256Hex(std::span<const uint8_t> data) {
  static constexpr char kHex[] = "0123456789abcdef";
  const auto raw = ComputeSha256Raw(data);
  std::string out(64u, '0');
  for (size_t i = 0; i < 32u; ++i) {
    out[i * 2u] = kHex[(raw[i] >> 4) & 0x0fu];
    out[i * 2u + 1u] = kHex[raw[i] & 0x0fu];
  }
  return out;
}

TlsHttp2Profile SynthesizeChromiumProfile(const ProfileSynthesisOptions& options) {
  TlsHttp2Profile profile;
  profile.chromium_milestone = std::clamp(
      options.chromium_milestone, kMinChromiumMilestone, kMaxChromiumMilestone);
  profile.synthesis_seed = options.seed;

  SplitMix64 rng(options.seed ^
                 (static_cast<uint64_t>(profile.chromium_milestone) << 32));

  auto pick_grease = [&]() -> uint16_t {
    return kGreaseValues[rng.NextBounded(kGreaseValues.size())];
  };

  auto& tls = profile.tls;
  tls.chromium_milestone = profile.chromium_milestone;
  tls.transport = TransportProtocol::kTcp;
  tls.legacy_version = kTlsVersion12;
  tls.has_sni_domain = options.has_sni_domain;
  tls.grease_enabled = options.enable_grease;
  tls.permute_extensions = options.permute_extensions;

  // Authentic BoringSSL cipher suite list.
  if (options.enable_grease) {
    tls.cipher_suites.push_back(pick_grease());
  }
  tls.cipher_suites.insert(
      tls.cipher_suites.end(),
      {
          kCipherTlsAes128GcmSha256,
          kCipherTlsAes256GcmSha384,
          kCipherTlsChacha20Poly1305Sha256,
          kCipherEcdheEcdsaAes128GcmSha256,
          kCipherEcdheRsaAes128GcmSha256,
          kCipherEcdheEcdsaAes256GcmSha384,
          kCipherEcdheRsaAes256GcmSha384,
          kCipherEcdheEcdsaChacha20Poly1305Sha256,
          kCipherEcdheRsaChacha20Poly1305Sha256,
          kCipherEcdheRsaAes128CbcSha,
          kCipherEcdheRsaAes256CbcSha,
          kCipherRsaAes128GcmSha256,
          kCipherRsaAes256GcmSha384,
          kCipherRsaAes128CbcSha,
          kCipherRsaAes256CbcSha,
      });

  // Post-quantum X25519MLKEM768 + classical ECDHE groups.
  const uint16_t group_grease = pick_grease();
  if (options.enable_grease) {
    tls.supported_groups.push_back(group_grease);
    tls.key_share_groups.push_back(group_grease);
  }
  tls.supported_groups.insert(
      tls.supported_groups.end(),
      {kGroupX25519MlKem768, kGroupX25519, kGroupSecp256r1, kGroupSecp384r1});
  tls.key_share_groups.insert(
      tls.key_share_groups.end(), {kGroupX25519MlKem768, kGroupX25519});

  if (options.enable_grease) {
    tls.supported_versions.push_back(pick_grease());
  }
  tls.supported_versions.push_back(kTlsVersion13);
  tls.supported_versions.push_back(kTlsVersion12);

  tls.signature_algorithms = {
      kSigAlgEcdsaSecp256r1Sha256, kSigAlgRsaPssRsaeSha256,
      kSigAlgRsaPkcs1Sha256,       kSigAlgEcdsaSecp384r1Sha384,
      kSigAlgRsaPssRsaeSha384,     kSigAlgRsaPkcs1Sha384,
      kSigAlgRsaPssRsaeSha512,     kSigAlgRsaPkcs1Sha512,
  };
  tls.alpn_protocols = {"h2", "http/1.1"};
  tls.cert_compression_algorithms = {kCertCompressionBrotli};
  tls.ec_point_formats = {0x00};
  tls.psk_key_exchange_modes = {0x01};

  // Build extensions list (BoringSSL style: leading GREASE + permuted core +
  // trailing GREASE + optional padding).
  std::vector<uint16_t> core_exts;
  if (options.has_sni_domain) {
    core_exts.push_back(kExtServerName);
  }
  core_exts.insert(
      core_exts.end(),
      {
          kExtExtendedMasterSecret,
          kExtRenegotiationInfo,
          kExtSupportedGroups,
          kExtEcPointFormats,
          kExtSessionTicket,
          kExtAlpn,
          kExtStatusRequest,
          kExtSignatureAlgorithms,
          kExtSignedCertificateTimestamp,
          kExtKeyShare,
          kExtPskKeyExchangeModes,
          kExtSupportedVersions,
          kExtCompressCertificate,
      });
  if (options.include_alps) {
    core_exts.push_back(kExtApplicationSettingsNew);
  }
  if (options.include_ech) {
    core_exts.push_back(kExtEncryptedClientHello);
  }

  if (options.permute_extensions && core_exts.size() > 1u) {
    for (size_t i = core_exts.size() - 1u; i > 0u; --i) {
      const size_t j = rng.NextBounded(i + 1u);
      std::swap(core_exts[i], core_exts[j]);
    }
  }

  if (options.enable_grease) {
    const uint16_t ext_grease_1 = pick_grease();
    uint16_t ext_grease_2 = pick_grease();
    if (ext_grease_2 == ext_grease_1) {
      ext_grease_2 = kGreaseValues[(rng.NextBounded(15u) + 1u) % 16u];
    }
    tls.extensions.push_back(ext_grease_1);
    tls.extensions.insert(tls.extensions.end(), core_exts.begin(),
                          core_exts.end());
    tls.extensions.push_back(ext_grease_2);
  } else {
    tls.extensions = std::move(core_exts);
  }

  // Authentic Chromium HTTP/2 SETTINGS + WINDOW_UPDATE + pseudo-header order.
  auto& h2 = profile.http2;
  h2.settings = {
      {kH2SettingHeaderTableSize, kChromiumH2HeaderTableSize},
      {kH2SettingEnablePush, kChromiumH2EnablePush},
      {kH2SettingInitialWindowSize, kChromiumH2InitialWindowSize},
      {kH2SettingMaxHeaderListSize, kChromiumH2MaxHeaderListSize},
  };
  h2.connection_window_update = kChromiumH2ConnectionWindowUpdate;
  h2.priority_frames = {};
  h2.pseudo_header_order = {
      H2PseudoHeader::kMethod,
      H2PseudoHeader::kAuthority,
      H2PseudoHeader::kScheme,
      H2PseudoHeader::kPath,
  };

  return profile;
}

Ja4Components ComputeJa4Detailed(const TlsClientHelloProfile& tls) {
  // Filter GREASE from ciphers and extensions.
  std::vector<uint16_t> non_grease_ciphers;
  for (const uint16_t c : tls.cipher_suites) {
    if (!IsGreaseValue(c)) {
      non_grease_ciphers.push_back(c);
    }
  }

  std::vector<uint16_t> non_grease_exts;
  std::vector<uint16_t> hashable_exts;
  for (const uint16_t ext : tls.extensions) {
    if (!IsGreaseValue(ext)) {
      non_grease_exts.push_back(ext);
      if (ext != kExtServerName && ext != kExtAlpn) {
        hashable_exts.push_back(ext);
      }
    }
  }

  Ja4Components out;
  out.ja4_a.reserve(10u);
  out.ja4_a.push_back(TransportCode(tls.transport));
  out.ja4_a.append(TlsVersionCode(ResolveEffectiveTlsVersion(tls)));
  out.ja4_a.push_back(tls.has_sni_domain ? 'd' : 'i');
  out.ja4_a.append(ToTwoDigitDecimal(non_grease_ciphers.size()));
  out.ja4_a.append(ToTwoDigitDecimal(non_grease_exts.size()));
  out.ja4_a.append(FormatAlpnToken(tls.alpn_protocols));

  std::sort(non_grease_ciphers.begin(), non_grease_ciphers.end());
  std::sort(hashable_exts.begin(), hashable_exts.end());

  const std::string raw_ciphers = JoinHex4(non_grease_ciphers);
  const std::string raw_exts = JoinHex4(hashable_exts);
  const std::string raw_sigalgs = JoinHex4(tls.signature_algorithms);

  out.ja4_b = raw_ciphers.empty() ? "000000000000" : Sha256Prefix12(raw_ciphers);

  std::string c_input = raw_exts;
  if (!raw_sigalgs.empty()) {
    c_input.push_back('_');
    c_input.append(raw_sigalgs);
  }
  out.ja4_c = c_input.empty() ? "000000000000" : Sha256Prefix12(c_input);

  out.ja4 = out.ja4_a + "_" + out.ja4_b + "_" + out.ja4_c;
  out.ja4_r = out.ja4_a + "_" + raw_ciphers + "_" + raw_exts + "_" + raw_sigalgs;
  return out;
}

std::string ComputeJa4(const TlsClientHelloProfile& tls) {
  return ComputeJa4Detailed(tls).ja4;
}

std::string ComputeAkamaiH2Fingerprint(const Http2SettingsProfile& http2) {
  std::string out;
  for (size_t i = 0; i < http2.settings.size(); ++i) {
    if (i > 0u) {
      out.push_back(';');
    }
    out.append(std::to_string(http2.settings[i].id));
    out.push_back(':');
    out.append(std::to_string(http2.settings[i].value));
  }
  out.push_back('|');
  out.append(std::to_string(http2.connection_window_update));
  out.push_back('|');
  if (http2.priority_frames.empty()) {
    out.push_back('0');
  } else {
    for (size_t i = 0; i < http2.priority_frames.size(); ++i) {
      if (i > 0u) {
        out.push_back(',');
      }
      const auto& f = http2.priority_frames[i];
      out.append(std::to_string(f.stream_id));
      out.push_back(':');
      out.push_back(f.exclusive ? '1' : '0');
      out.push_back(':');
      out.append(std::to_string(f.dependency_stream_id));
      out.push_back(':');
      out.append(std::to_string(static_cast<unsigned int>(f.weight)));
    }
  }
  out.push_back('|');
  for (size_t i = 0; i < http2.pseudo_header_order.size(); ++i) {
    if (i > 0u) {
      out.push_back(',');
    }
    out.push_back(PseudoHeaderChar(http2.pseudo_header_order[i]));
  }
  return out;
}

ParityVerificationResult VerifyTlsHttp2Parity(const TlsHttp2Profile& profile) {
  ParityVerificationResult res;
  res.computed_ja4 = ComputeJa4(profile.tls);
  res.computed_akamai_h2 = ComputeAkamaiH2Fingerprint(profile.http2);

  if (profile.chromium_milestone < kMinChromiumMilestone ||
      profile.chromium_milestone > kMaxChromiumMilestone) {
    AddIssue(res, "MILESTONE_OUT_OF_RANGE",
             "Chromium milestone must be in M144-M158.");
  }

  // TLS 1.3 + BoringSSL cipher checks.
  if (!ContainsU16(profile.tls.supported_versions, kTlsVersion13)) {
    AddIssue(res, "TLS13_MISSING", "TLS 1.3 (0x0304) missing from supported_versions.");
  }
  if (!ContainsU16(profile.tls.cipher_suites, kCipherTlsAes128GcmSha256) ||
      !ContainsU16(profile.tls.cipher_suites, kCipherTlsAes256GcmSha384) ||
      !ContainsU16(profile.tls.cipher_suites,
                   kCipherTlsChacha20Poly1305Sha256)) {
    AddIssue(res, "TLS13_CIPHERS_INCOMPLETE",
             "Missing required BoringSSL TLS 1.3 cipher suites.");
  }

  // Post-quantum X25519MLKEM768 check.
  if (!ContainsU16(profile.tls.supported_groups, kGroupX25519MlKem768)) {
    AddIssue(res, "PQ_GROUP_MISSING",
             "X25519MLKEM768 (0x11ec) missing from supported_groups.");
  }
  if (!ContainsU16(profile.tls.key_share_groups, kGroupX25519MlKem768)) {
    AddIssue(res, "PQ_KEY_SHARE_MISSING",
             "X25519MLKEM768 (0x11ec) missing from key_share_groups.");
  }

  // GREASE check.
  if (profile.tls.grease_enabled) {
    const bool cipher_grease = std::any_of(
        profile.tls.cipher_suites.begin(), profile.tls.cipher_suites.end(),
        IsGreaseValue);
    const bool ext_grease = std::any_of(
        profile.tls.extensions.begin(), profile.tls.extensions.end(),
        IsGreaseValue);
    if (!cipher_grease || !ext_grease) {
      AddIssue(res, "GREASE_MISSING",
               "GREASE enabled but missing from cipher_suites or extensions.");
    }
  }

  // ALPN check ("h2" preferred before "http/1.1").
  if (profile.tls.alpn_protocols.size() < 2u ||
      profile.tls.alpn_protocols[0] != "h2" ||
      profile.tls.alpn_protocols[1] != "http/1.1") {
    AddIssue(res, "ALPN_MISMATCH",
             "ALPN must advertise ['h2', 'http/1.1'] in BoringSSL order.");
  }

  // HTTP/2 SETTINGS + WINDOW_UPDATE + pseudo-header order check.
  auto find_setting = [&](uint16_t id) -> const H2Setting* {
    for (const auto& s : profile.http2.settings) {
      if (s.id == id) {
        return &s;
      }
    }
    return nullptr;
  };

  const auto* hts = find_setting(kH2SettingHeaderTableSize);
  const auto* push = find_setting(kH2SettingEnablePush);
  const auto* iws = find_setting(kH2SettingInitialWindowSize);
  const auto* mhls = find_setting(kH2SettingMaxHeaderListSize);

  if (!hts || hts->value != kChromiumH2HeaderTableSize) {
    AddIssue(res, "H2_HEADER_TABLE_SIZE", "Expected HEADER_TABLE_SIZE=65536.");
  }
  if (!push || push->value != kChromiumH2EnablePush) {
    AddIssue(res, "H2_ENABLE_PUSH", "Expected ENABLE_PUSH=0.");
  }
  if (!iws || iws->value != kChromiumH2InitialWindowSize) {
    AddIssue(res, "H2_INITIAL_WINDOW_SIZE", "Expected INITIAL_WINDOW_SIZE=6291456.");
  }
  if (!mhls || mhls->value != kChromiumH2MaxHeaderListSize) {
    AddIssue(res, "H2_MAX_HEADER_LIST_SIZE", "Expected MAX_HEADER_LIST_SIZE=262144.");
  }
  if (profile.http2.connection_window_update != kChromiumH2ConnectionWindowUpdate) {
    AddIssue(res, "H2_WINDOW_UPDATE", "Expected connection WINDOW_UPDATE=15663105.");
  }
  const std::vector<H2PseudoHeader> expected_order = {
      H2PseudoHeader::kMethod, H2PseudoHeader::kAuthority,
      H2PseudoHeader::kScheme, H2PseudoHeader::kPath};
  if (profile.http2.pseudo_header_order != expected_order) {
    AddIssue(res, "H2_PSEUDO_ORDER", "Expected Chromium pseudo-header order m,a,s,p.");
  }

  return res;
}

namespace {

inline constexpr std::size_t kMaxProfileIdLength = 256u;
inline constexpr std::size_t kMaxTopLevelSiteLength = 512u;
inline constexpr std::uint64_t kFnv1a64OffsetBasis = 14695981039346656037ULL;
inline constexpr std::uint64_t kFnv1a64Prime = 1099511628211ULL;

[[nodiscard]] constexpr bool IsAsciiAlpha(unsigned char c) noexcept {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

[[nodiscard]] constexpr bool IsAsciiDigit(unsigned char c) noexcept {
  return c >= '0' && c <= '9';
}

[[nodiscard]] constexpr bool IsAsciiHexDigit(unsigned char c) noexcept {
  return IsAsciiDigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

[[nodiscard]] constexpr bool IsValidScheme(std::string_view scheme) noexcept {
  if (scheme.empty() || !IsAsciiAlpha(static_cast<unsigned char>(scheme.front()))) {
    return false;
  }
  for (const char ch : scheme) {
    const auto c = static_cast<unsigned char>(ch);
    if (!IsAsciiAlpha(c) && !IsAsciiDigit(c) && c != '+' && c != '-' && c != '.') {
      return false;
    }
  }
  return true;
}

[[nodiscard]] constexpr bool IsValidPort(std::string_view port) noexcept {
  if (port.empty() || port.size() > 5u) {
    return false;
  }
  std::uint32_t value = 0u;
  for (const char ch : port) {
    const auto c = static_cast<unsigned char>(ch);
    if (!IsAsciiDigit(c)) {
      return false;
    }
    value = value * 10u + static_cast<std::uint32_t>(c - '0');
  }
  return value >= 1u && value <= 65535u;
}

[[nodiscard]] constexpr bool IsValidHost(std::string_view host) noexcept {
  if (host.empty()) {
    return false;
  }
  if (host.front() == '[') {
    if (host.back() != ']' || host.size() < 3u) {
      return false;
    }
    const std::string_view inner = host.substr(1u, host.size() - 2u);
    bool has_colon = false;
    for (const char ch : inner) {
      const auto c = static_cast<unsigned char>(ch);
      if (c == ':') {
        has_colon = true;
      } else if (!IsAsciiHexDigit(c) && c != '.') {
        return false;
      }
    }
    return has_colon;
  }

  if (host.front() == '.' || host.back() == '.' ||
      host.front() == '-' || host.back() == '-') {
    return false;
  }
  bool prev_dot = false;
  for (const char ch : host) {
    const auto c = static_cast<unsigned char>(ch);
    if (c == '.') {
      if (prev_dot) {
        return false;
      }
      prev_dot = true;
    } else if (IsAsciiAlpha(c) || IsAsciiDigit(c) || c == '-') {
      prev_dot = false;
    } else {
      return false;
    }
  }
  return true;
}

[[nodiscard]] constexpr bool IsValidAuthority(std::string_view authority) noexcept {
  if (authority.empty()) {
    return false;
  }
  if (authority.front() == '[') {
    const std::size_t close_bracket = authority.find(']');
    if (close_bracket == std::string_view::npos) {
      return false;
    }
    const std::string_view host = authority.substr(0u, close_bracket + 1u);
    if (!IsValidHost(host)) {
      return false;
    }
    if (close_bracket + 1u == authority.size()) {
      return true;
    }
    if (authority[close_bracket + 1u] != ':') {
      return false;
    }
    return IsValidPort(authority.substr(close_bracket + 2u));
  }

  const std::size_t colon = authority.find(':');
  if (colon == std::string_view::npos) {
    return IsValidHost(authority);
  }
  if (authority.find(':', colon + 1u) != std::string_view::npos) {
    return false;
  }
  return IsValidHost(authority.substr(0u, colon)) &&
         IsValidPort(authority.substr(colon + 1u));
}

constexpr void Fnv1aUpdateByte(std::uint64_t& hash, std::uint8_t byte) noexcept {
  hash ^= static_cast<std::uint64_t>(byte);
  hash *= kFnv1a64Prime;
}

constexpr void Fnv1aUpdateU64Le(std::uint64_t& hash, std::uint64_t value) noexcept {
  for (unsigned int shift = 0u; shift < 64u; shift += 8u) {
    Fnv1aUpdateByte(hash, static_cast<std::uint8_t>((value >> shift) & 0xffu));
  }
}

[[nodiscard]] constexpr std::uint8_t AsciiToLower(std::uint8_t c) noexcept {
  return (c >= 'A' && c <= 'Z') ? static_cast<std::uint8_t>(c + ('a' - 'A')) : c;
}

inline constexpr std::size_t kMaxEchHostnameLength = 253u;
inline constexpr std::size_t kMaxKeyShareCsvLength = 1024u;
inline constexpr std::size_t kMaxKeyShareTokenLength = 32u;
inline constexpr std::size_t kMaxQuicParamsCsvLength = 4096u;

[[nodiscard]] constexpr bool HasAsciiControlByte(std::string_view value) noexcept {
  if (value.data() == nullptr) {
    return !value.empty();
  }
  for (const char ch : value) {
    const auto c = static_cast<unsigned char>(ch);
    if (c < 0x20u || c == 0x7fu) {
      return true;
    }
  }
  return false;
}

}  // namespace

bool ValidateTlsSessionPartitionKey(const std::string& profile_id,
                                    const std::string& top_level_site) {
  if (profile_id.empty() || profile_id.size() > kMaxProfileIdLength) {
    return false;
  }
  for (const char ch : profile_id) {
    const auto c = static_cast<unsigned char>(ch);
    if (c < 0x21u || c > 0x7eu) {
      return false;
    }
  }

  if (top_level_site.empty() || top_level_site.size() > kMaxTopLevelSiteLength) {
    return false;
  }
  for (const char ch : top_level_site) {
    const auto c = static_cast<unsigned char>(ch);
    if (c < 0x21u || c > 0x7eu) {
      return false;
    }
  }

  const std::string_view site(top_level_site);
  const std::size_t scheme_sep = site.find("://");
  if (scheme_sep != std::string_view::npos) {
    const std::string_view scheme = site.substr(0u, scheme_sep);
    const std::string_view authority = site.substr(scheme_sep + 3u);
    return IsValidScheme(scheme) && IsValidAuthority(authority);
  }
  return IsValidAuthority(site);
}

std::uint64_t ComputeFpiTlsPartitionHash(const std::string& profile_id,
                                         const std::string& top_level_site) {
  if (!ValidateTlsSessionPartitionKey(profile_id, top_level_site)) {
    return 0ULL;
  }

  std::uint64_t hash = kFnv1a64OffsetBasis;

  constexpr std::string_view kDomainTag = "prism:fpi:tls:v1";
  for (const char ch : kDomainTag) {
    Fnv1aUpdateByte(hash, static_cast<std::uint8_t>(ch));
  }
  Fnv1aUpdateByte(hash, 0x00u);

  Fnv1aUpdateU64Le(hash, static_cast<std::uint64_t>(profile_id.size()));
  for (const char ch : profile_id) {
    Fnv1aUpdateByte(hash, static_cast<std::uint8_t>(ch));
  }
  Fnv1aUpdateByte(hash, 0x00u);

  Fnv1aUpdateU64Le(hash, static_cast<std::uint64_t>(top_level_site.size()));
  for (const char ch : top_level_site) {
    Fnv1aUpdateByte(hash, AsciiToLower(static_cast<std::uint8_t>(ch)));
  }

  return hash == 0ULL ? 1ULL : hash;
}

bool VerifyTlsSessionTicketPartition(const std::string& profile_a,
                                     const std::string& top_site_a,
                                     const std::string& profile_b,
                                     const std::string& top_site_b) {
  if (!ValidateTlsSessionPartitionKey(profile_a, top_site_a) ||
      !ValidateTlsSessionPartitionKey(profile_b, top_site_b)) {
    return false;
  }
  if (profile_a != profile_b) {
    return false;
  }
  if (top_site_a.size() != top_site_b.size()) {
    return false;
  }
  for (std::size_t i = 0; i < top_site_a.size(); ++i) {
    if (AsciiToLower(static_cast<std::uint8_t>(top_site_a[i])) !=
        AsciiToLower(static_cast<std::uint8_t>(top_site_b[i]))) {
      return false;
    }
  }
  const std::uint64_t hash_a = ComputeFpiTlsPartitionHash(profile_a, top_site_a);
  const std::uint64_t hash_b = ComputeFpiTlsPartitionHash(profile_b, top_site_b);
  return hash_a != 0ULL && hash_a == hash_b;
}

bool IsAlpsProtocolAllowed(std::string_view alpn) noexcept {
  return alpn == "h2" || alpn == "h3";
}

bool IsEchConfigCachePartitionValid(std::string_view profile_id,
                                    std::string_view hostname) noexcept {
  if (profile_id.empty() || profile_id.data() == nullptr ||
      profile_id.size() > kMaxProfileIdLength || hostname.empty() ||
      hostname.data() == nullptr || hostname.size() > kMaxEchHostnameLength) {
    return false;
  }
  return !HasAsciiControlByte(profile_id) && !HasAsciiControlByte(hostname);
}

bool VerifyTlsKeyShareGroupOrder(const std::string& groups_csv) {
  if (groups_csv.empty() || groups_csv.size() > kMaxKeyShareCsvLength) {
    return false;
  }

  std::vector<uint16_t> parsed_groups;
  parsed_groups.reserve(4u);

  std::size_t pos = 0u;
  while (true) {
    const std::size_t comma = groups_csv.find(',', pos);
    const std::size_t end =
        (comma == std::string::npos) ? groups_csv.size() : comma;

    std::size_t tok_start = pos;
    std::size_t tok_end = end;
    while (tok_start < tok_end &&
           (groups_csv[tok_start] == ' ' || groups_csv[tok_start] == '\t')) {
      ++tok_start;
    }
    while (tok_end > tok_start &&
           (groups_csv[tok_end - 1u] == ' ' || groups_csv[tok_end - 1u] == '\t')) {
      --tok_end;
    }

    if (tok_start == tok_end ||
        (tok_end - tok_start) > kMaxKeyShareTokenLength ||
        parsed_groups.size() >= 4u) {
      return false;
    }

    std::string normalized;
    normalized.reserve(tok_end - tok_start);
    for (std::size_t i = tok_start; i < tok_end; ++i) {
      const auto ch = static_cast<unsigned char>(groups_csv[i]);
      if (!IsAsciiAlpha(ch) && !IsAsciiDigit(ch)) {
        return false;
      }
      normalized.push_back(static_cast<char>(AsciiToLower(ch)));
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
      return false;
    }

    if (ContainsU16(parsed_groups, group_id)) {
      return false;
    }
    parsed_groups.push_back(group_id);

    if (comma == std::string::npos) {
      break;
    }
    pos = comma + 1u;
  }

  static const std::vector<uint16_t> kCanonicalPq = {
      kGroupX25519MlKem768, kGroupX25519};
  static const std::vector<uint16_t> kCanonicalDual = {
      kGroupX25519, kGroupSecp256r1};
  static const std::vector<uint16_t> kCanonicalTriple = {
      kGroupX25519, kGroupSecp256r1, kGroupSecp384r1};
  static const std::vector<uint16_t> kCanonicalSingle = {kGroupX25519};

  return parsed_groups == kCanonicalPq || parsed_groups == kCanonicalDual ||
         parsed_groups == kCanonicalTriple || parsed_groups == kCanonicalSingle;
}

bool ValidateQuicTransportParamsOrder(std::string_view params_csv) noexcept {
  if (params_csv.empty() || params_csv.data() == nullptr ||
      params_csv.size() > kMaxQuicParamsCsvLength) {
    return false;
  }

  auto ascii_equals_icase = [](std::string_view lhs,
                               std::string_view rhs) noexcept -> bool {
    if (lhs.size() != rhs.size()) {
      return false;
    }
    for (std::size_t i = 0u; i < lhs.size(); ++i) {
      if (AsciiToLower(static_cast<std::uint8_t>(lhs[i])) !=
          static_cast<std::uint8_t>(rhs[i])) {
        return false;
      }
    }
    return true;
  };

  std::uint16_t seen_mask = 0u;
  std::size_t token_count = 0u;
  std::size_t pos = 0u;

  while (true) {
    const std::size_t comma = params_csv.find(',', pos);
    std::string_view token = (comma == std::string_view::npos)
                                 ? params_csv.substr(pos)
                                 : params_csv.substr(pos, comma - pos);
    while (!token.empty() && (token.front() == ' ' || token.front() == '\t')) {
      token.remove_prefix(1u);
    }
    while (!token.empty() && (token.back() == ' ' || token.back() == '\t')) {
      token.remove_suffix(1u);
    }
    if (token.empty()) {
      return false;
    }

    std::uint16_t bit = 0u;
    if (ascii_equals_icase(token, "initial_max_data")) {
      bit = static_cast<std::uint16_t>(1u << 0);
    } else if (ascii_equals_icase(token, "initial_max_stream_data_bidi_local")) {
      bit = static_cast<std::uint16_t>(1u << 1);
    } else if (ascii_equals_icase(token, "initial_max_stream_data_bidi_remote")) {
      bit = static_cast<std::uint16_t>(1u << 2);
    } else if (ascii_equals_icase(token, "initial_max_stream_data_uni")) {
      bit = static_cast<std::uint16_t>(1u << 3);
    } else if (ascii_equals_icase(token, "initial_max_streams_bidi")) {
      bit = static_cast<std::uint16_t>(1u << 4);
    } else if (ascii_equals_icase(token, "initial_max_streams_uni")) {
      bit = static_cast<std::uint16_t>(1u << 5);
    } else if (ascii_equals_icase(token, "max_idle_timeout")) {
      bit = static_cast<std::uint16_t>(1u << 6);
    } else if (ascii_equals_icase(token, "max_udp_payload_size")) {
      bit = static_cast<std::uint16_t>(1u << 7);
    } else if (ascii_equals_icase(token, "active_connection_id_limit")) {
      bit = static_cast<std::uint16_t>(1u << 8);
    } else if (ascii_equals_icase(token, "max_datagram_frame_size")) {
      bit = static_cast<std::uint16_t>(1u << 9);
    } else {
      return false;
    }

    if ((seen_mask & bit) != 0u) {
      return false;
    }
    seen_mask = static_cast<std::uint16_t>(seen_mask | bit);
    ++token_count;

    if (comma == std::string_view::npos) {
      break;
    }
    pos = comma + 1u;
  }

  return token_count > 0u;
}

std::uint32_t ClampQuicAckDelayExponent(std::uint32_t raw_exponent) noexcept {
  constexpr std::uint32_t kMinQuicAckDelayExponent = 3u;
  constexpr std::uint32_t kMaxQuicAckDelayExponent = 8u;
  if (raw_exponent < kMinQuicAckDelayExponent) {
    return kMinQuicAckDelayExponent;
  }
  if (raw_exponent > kMaxQuicAckDelayExponent) {
    return kMaxQuicAckDelayExponent;
  }
  return raw_exponent;
}

uint64_t ClampKeyUpdateRecordCadence(uint64_t raw_records) noexcept {
  constexpr uint64_t kMinKeyUpdateRecords = 65536ULL;
  constexpr uint64_t kMaxKeyUpdateRecords = 16777216ULL;
  if (raw_records <= kMinKeyUpdateRecords) {
    return kMinKeyUpdateRecords;
  }
  if (raw_records >= kMaxKeyUpdateRecords) {
    return kMaxKeyUpdateRecords;
  }
  return std::bit_floor(raw_records);
}

uint32_t BucketQuicPathChallengePaddingBytes(uint32_t raw_bytes) noexcept {
  constexpr uint32_t kQuicPaddingTier1 = 1200u;
  constexpr uint32_t kQuicPaddingTier2 = 1280u;
  constexpr uint32_t kQuicPaddingTier3 = 1350u;
  constexpr uint32_t kQuicPaddingTier4 = 1440u;
  if (raw_bytes <= kQuicPaddingTier1) {
    return kQuicPaddingTier1;
  }
  if (raw_bytes <= kQuicPaddingTier2) {
    return kQuicPaddingTier2;
  }
  if (raw_bytes <= kQuicPaddingTier3) {
    return kQuicPaddingTier3;
  }
  return kQuicPaddingTier4;
}

}  // namespace prism::tls
