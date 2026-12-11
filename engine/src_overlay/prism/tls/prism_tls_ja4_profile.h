// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
#ifndef PRISM_TLS_JA4_PROFILE_H_
#define PRISM_TLS_JA4_PROFILE_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace prism::tls {

// Supported Chromium milestone window for Prism Browser v7.0.0 (Wave 4).
inline constexpr uint32_t kMinChromiumMilestone = 144;
inline constexpr uint32_t kMaxChromiumMilestone = 158;

// TLS protocol versions (wire values).
inline constexpr uint16_t kTlsVersion10 = 0x0301;
inline constexpr uint16_t kTlsVersion11 = 0x0302;
inline constexpr uint16_t kTlsVersion12 = 0x0303;
inline constexpr uint16_t kTlsVersion13 = 0x0304;

// Authentic BoringSSL / Chromium cipher suites (TLS 1.3 + TLS 1.2).
inline constexpr uint16_t kCipherTlsAes128GcmSha256 = 0x1301;
inline constexpr uint16_t kCipherTlsAes256GcmSha384 = 0x1302;
inline constexpr uint16_t kCipherTlsChacha20Poly1305Sha256 = 0x1303;
inline constexpr uint16_t kCipherEcdheEcdsaAes128GcmSha256 = 0xc02b;
inline constexpr uint16_t kCipherEcdheRsaAes128GcmSha256 = 0xc02f;
inline constexpr uint16_t kCipherEcdheEcdsaAes256GcmSha384 = 0xc02c;
inline constexpr uint16_t kCipherEcdheRsaAes256GcmSha384 = 0xc030;
inline constexpr uint16_t kCipherEcdheEcdsaChacha20Poly1305Sha256 = 0xcca9;
inline constexpr uint16_t kCipherEcdheRsaChacha20Poly1305Sha256 = 0xcca8;
inline constexpr uint16_t kCipherEcdheRsaAes128CbcSha = 0xc013;
inline constexpr uint16_t kCipherEcdheRsaAes256CbcSha = 0xc014;
inline constexpr uint16_t kCipherRsaAes128GcmSha256 = 0x009c;
inline constexpr uint16_t kCipherRsaAes256GcmSha384 = 0x009d;
inline constexpr uint16_t kCipherRsaAes128CbcSha = 0x002f;
inline constexpr uint16_t kCipherRsaAes256CbcSha = 0x0035;

// Named groups including post-quantum hybrid X25519MLKEM768 (IANA 0x11ec).
inline constexpr uint16_t kGroupX25519MlKem768 = 0x11ec;
inline constexpr uint16_t kGroupX25519 = 0x001d;
inline constexpr uint16_t kGroupSecp256r1 = 0x0017;
inline constexpr uint16_t kGroupSecp384r1 = 0x0018;

// TLS extension code points used by BoringSSL in Chromium M144-M158.
inline constexpr uint16_t kExtServerName = 0x0000;
inline constexpr uint16_t kExtStatusRequest = 0x0005;
inline constexpr uint16_t kExtSupportedGroups = 0x000a;
inline constexpr uint16_t kExtEcPointFormats = 0x000b;
inline constexpr uint16_t kExtSignatureAlgorithms = 0x000d;
inline constexpr uint16_t kExtAlpn = 0x0010;
inline constexpr uint16_t kExtSignedCertificateTimestamp = 0x0012;
inline constexpr uint16_t kExtPadding = 0x0015;
inline constexpr uint16_t kExtExtendedMasterSecret = 0x0017;
inline constexpr uint16_t kExtCompressCertificate = 0x001b;
inline constexpr uint16_t kExtSessionTicket = 0x0023;
inline constexpr uint16_t kExtSupportedVersions = 0x002b;
inline constexpr uint16_t kExtPskKeyExchangeModes = 0x002d;
inline constexpr uint16_t kExtKeyShare = 0x0033;
inline constexpr uint16_t kExtApplicationSettingsLegacy = 0x4469;
inline constexpr uint16_t kExtApplicationSettingsNew = 0x44cd;
inline constexpr uint16_t kExtEncryptedClientHello = 0xfe0d;
inline constexpr uint16_t kExtRenegotiationInfo = 0xff01;

// Signature algorithms in BoringSSL's canonical preference order.
inline constexpr uint16_t kSigAlgEcdsaSecp256r1Sha256 = 0x0403;
inline constexpr uint16_t kSigAlgRsaPssRsaeSha256 = 0x0804;
inline constexpr uint16_t kSigAlgRsaPkcs1Sha256 = 0x0401;
inline constexpr uint16_t kSigAlgEcdsaSecp384r1Sha384 = 0x0503;
inline constexpr uint16_t kSigAlgRsaPssRsaeSha384 = 0x0805;
inline constexpr uint16_t kSigAlgRsaPkcs1Sha384 = 0x0501;
inline constexpr uint16_t kSigAlgRsaPssRsaeSha512 = 0x0806;
inline constexpr uint16_t kSigAlgRsaPkcs1Sha512 = 0x0601;

// Certificate compression algorithms (RFC 8879).
inline constexpr uint16_t kCertCompressionBrotli = 0x0002;

// HTTP/2 SETTINGS identifiers (RFC 9113) and authentic Chromium values.
inline constexpr uint16_t kH2SettingHeaderTableSize = 0x0001;
inline constexpr uint16_t kH2SettingEnablePush = 0x0002;
inline constexpr uint16_t kH2SettingMaxConcurrentStreams = 0x0003;
inline constexpr uint16_t kH2SettingInitialWindowSize = 0x0004;
inline constexpr uint16_t kH2SettingMaxFrameSize = 0x0005;
inline constexpr uint16_t kH2SettingMaxHeaderListSize = 0x0006;

inline constexpr uint32_t kChromiumH2HeaderTableSize = 65536;
inline constexpr uint32_t kChromiumH2EnablePush = 0;
inline constexpr uint32_t kChromiumH2InitialWindowSize = 6291456;
inline constexpr uint32_t kChromiumH2MaxHeaderListSize = 262144;
// 15 MiB connection flow-control window (15728640) minus default 65535.
inline constexpr uint32_t kChromiumH2ConnectionWindowUpdate = 15663105;

// RFC 8701 GREASE code points.
inline constexpr std::array<uint16_t, 16> kGreaseValues = {
    0x0a0a, 0x1a1a, 0x2a2a, 0x3a3a, 0x4a4a, 0x5a5a, 0x6a6a, 0x7a7a,
    0x8a8a, 0x9a9a, 0xaaaa, 0xbaba, 0xcaca, 0xdada, 0xeaea, 0xfafa,
};

[[nodiscard]] constexpr bool IsGreaseValue(uint16_t value) noexcept {
  const uint8_t hi = static_cast<uint8_t>((value >> 8) & 0xffu);
  const uint8_t lo = static_cast<uint8_t>(value & 0xffu);
  return hi == lo && (lo & 0x0fu) == 0x0au;
}

enum class TransportProtocol : uint8_t {
  kTcp,
  kQuic,
  kDtls,
};

enum class H2PseudoHeader : uint8_t {
  kMethod,     // 'm'
  kAuthority,  // 'a'
  kScheme,     // 's'
  kPath,       // 'p'
};

struct H2Setting {
  uint16_t id = 0;
  uint32_t value = 0;
};

struct H2PriorityFrame {
  uint32_t stream_id = 0;
  bool exclusive = false;
  uint32_t dependency_stream_id = 0;
  uint8_t weight = 0;
};

struct Http2SettingsProfile {
  std::vector<H2Setting> settings;
  uint32_t connection_window_update = 0;
  std::vector<H2PriorityFrame> priority_frames;
  std::vector<H2PseudoHeader> pseudo_header_order;
};

struct TlsClientHelloProfile {
  uint32_t chromium_milestone = kMaxChromiumMilestone;
  TransportProtocol transport = TransportProtocol::kTcp;
  uint16_t legacy_version = kTlsVersion12;
  bool has_sni_domain = true;
  bool grease_enabled = true;
  bool permute_extensions = true;

  std::vector<uint16_t> cipher_suites;
  std::vector<uint16_t> extensions;
  std::vector<uint16_t> supported_groups;
  std::vector<uint16_t> key_share_groups;
  std::vector<uint16_t> supported_versions;
  std::vector<uint16_t> signature_algorithms;
  std::vector<std::string> alpn_protocols;
  std::vector<uint16_t> cert_compression_algorithms;
  std::vector<uint8_t> ec_point_formats;
  std::vector<uint8_t> psk_key_exchange_modes;
};

struct TlsHttp2Profile {
  uint32_t chromium_milestone = kMaxChromiumMilestone;
  uint64_t synthesis_seed = 0;
  TlsClientHelloProfile tls;
  Http2SettingsProfile http2;
};

struct ProfileSynthesisOptions {
  uint32_t chromium_milestone = kMaxChromiumMilestone;
  uint64_t seed = 0x505249534d373030ULL;  // "PRISM700"
  bool has_sni_domain = true;
  bool enable_grease = true;
  bool permute_extensions = true;
  bool include_alps = true;
  bool include_ech = true;
};

struct Ja4Components {
  std::string ja4_a;
  std::string ja4_b;
  std::string ja4_c;
  std::string ja4;    // "<ja4_a>_<ja4_b>_<ja4_c>"
  std::string ja4_r;  // Raw sorted hex lists without hashing
};

struct ParityIssue {
  std::string code;
  std::string message;
};

struct ParityVerificationResult {
  bool ok = true;
  std::vector<ParityIssue> issues;
  std::string computed_ja4;
  std::string computed_akamai_h2;
};

[[nodiscard]] TlsHttp2Profile SynthesizeChromiumProfile(
    const ProfileSynthesisOptions& options = {});

[[nodiscard]] Ja4Components ComputeJa4Detailed(
    const TlsClientHelloProfile& tls);

[[nodiscard]] std::string ComputeJa4(const TlsClientHelloProfile& tls);

[[nodiscard]] std::string ComputeAkamaiH2Fingerprint(
    const Http2SettingsProfile& http2);

[[nodiscard]] ParityVerificationResult VerifyTlsHttp2Parity(
    const TlsHttp2Profile& profile);

[[nodiscard]] std::string Sha256Hex(std::span<const uint8_t> data);

// Tor First-Party Isolation (FPI) TLS session ticket partitioning helpers.
[[nodiscard]] bool ValidateTlsSessionPartitionKey(
    const std::string& profile_id,
    const std::string& top_level_site);

[[nodiscard]] std::uint64_t ComputeFpiTlsPartitionHash(
    const std::string& profile_id,
    const std::string& top_level_site);

[[nodiscard]] bool VerifyTlsSessionTicketPartition(
    const std::string& profile_a,
    const std::string& top_site_a,
    const std::string& profile_b,
    const std::string& top_site_b);

// ALPS and Encrypted Client Hello (ECH) config cache partitioning helpers.
[[nodiscard]] bool IsAlpsProtocolAllowed(std::string_view alpn) noexcept;

[[nodiscard]] bool IsEchConfigCachePartitionValid(
    std::string_view profile_id,
    std::string_view hostname) noexcept;

[[nodiscard]] bool VerifyTlsKeyShareGroupOrder(const std::string& groups_csv);

// QUIC transport parameter canonical allowlist validation (RFC 9000 / RFC 9221).
[[nodiscard]] bool ValidateQuicTransportParamsOrder(
    std::string_view params_csv) noexcept;

// Clamps QUIC ack_delay_exponent (RFC 9000) into [3u, 8u] to limit stack
// fingerprinting surface.
[[nodiscard]] std::uint32_t ClampQuicAckDelayExponent(
    std::uint32_t raw_exponent) noexcept;

// Clamps TLS 1.3 KeyUpdate record cadence into canonical power-of-two buckets
// in [65536, 16777216] so rekey cadence cannot act as a side-channel.
[[nodiscard]] uint64_t ClampKeyUpdateRecordCadence(
    uint64_t raw_records) noexcept;

// Buckets QUIC PATH_CHALLENGE padding byte counts into fixed Tor/Wayfern-inspired
// tiers (1200, 1280, 1350, 1440) to reduce MTU/padding fingerprinting surface.
[[nodiscard]] uint32_t BucketQuicPathChallengePaddingBytes(
    uint32_t raw_bytes) noexcept;

}  // namespace prism::tls

#endif  // PRISM_TLS_JA4_PROFILE_H_
