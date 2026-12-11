// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Deep Edge-Case Unit Tests for CryptoVault, SyncBundle,
// DeviceCaptureStore, and ProfileStore

#include "../src/vault/crypto_vault.h"
#include "../src/anchors/device_capture.h"
#include "../src/profiles/profile_store.h"
#include "../src/vault/sync_bundle.h"

#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

// Weak fallback for standalone daemon unit-test builds that do not link
// libprism_engine.so; overridden automatically when the engine C-ABI is linked.
extern "C" __attribute__((weak)) int32_t prism_webgl_validate_pair(
    const char* os_family,
    const char* renderer) {
  if (!os_family || !*os_family || !renderer || !*renderer) {
    return -1;
  }
  auto to_lower = [](const char* s) {
    std::string out(s);
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
      return static_cast<char>(std::tolower(c));
    });
    return out;
  };
  const std::string os = to_lower(os_family);
  const std::string rend = to_lower(renderer);
  const bool has_metal =
      rend.find("metal") != std::string::npos ||
      rend.find("apple m") != std::string::npos ||
      rend.find("apple gpu") != std::string::npos;
  const bool has_d3d =
      rend.find("direct3d") != std::string::npos ||
      rend.find("d3d11") != std::string::npos ||
      rend.find("d3d12") != std::string::npos ||
      rend.find("d3d9") != std::string::npos;
  const bool has_mobile =
      rend.find("adreno") != std::string::npos ||
      rend.find("mali") != std::string::npos ||
      rend.find("powervr") != std::string::npos ||
      rend.find("xclipse") != std::string::npos;
  const bool has_mesa =
      rend.find("mesa") != std::string::npos ||
      rend.find("radeonsi") != std::string::npos;

  if (os == "windows") return (!has_metal && !has_mobile && !has_mesa) ? 1 : 0;
  if (os == "macos") return (!has_d3d && !has_mobile && !has_mesa) ? 1 : 0;
  if (os == "linux") return (!has_d3d && !has_metal && !has_mobile) ? 1 : 0;
  if (os == "android") return (!has_d3d && !has_metal) ? 1 : 0;
  return 0;
}

namespace {

void Require(bool condition, const char* expr, int line) {
  if (!condition) {
    std::cerr << "FAIL at line " << line << ": " << expr << '\n';
    std::exit(1);
  }
}

#define PRISM_REQUIRE(cond) Require((cond), #cond, __LINE__)

class ScopedTempDir {
 public:
  explicit ScopedTempDir(std::string_view prefix) {
    static std::atomic<uint64_t> counter{0};
    const auto now_ns =
        std::chrono::steady_clock::now().time_since_epoch().count();
    const uint64_t seq = counter.fetch_add(1, std::memory_order_relaxed);
    std::ostringstream name;
    name << prefix << '_' << static_cast<long long>(::getpid()) << '_' << now_ns
         << '_' << seq;
    path_ = std::filesystem::temp_directory_path() / name.str();
    std::error_code ec;
    std::filesystem::create_directories(path_, ec);
    PRISM_REQUIRE(!ec);
  }

  ~ScopedTempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path_, ec);
  }

  ScopedTempDir(const ScopedTempDir&) = delete;
  ScopedTempDir& operator=(const ScopedTempDir&) = delete;

  const std::filesystem::path& path() const { return path_; }

 private:
  std::filesystem::path path_;
};

char FlipHexChar(char c) {
  return (c == '0') ? '1' : '0';
}

std::string ToUpperAscii(std::string s) {
  for (char& c : s) {
    c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  }
  return s;
}

void WriteRawFile(const std::filesystem::path& p, std::string_view content) {
  std::ofstream out(p, std::ios::binary | std::ios::trunc);
  PRISM_REQUIRE(out.good());
  out.write(content.data(), static_cast<std::streamsize>(content.size()));
  out.flush();
  PRISM_REQUIRE(out.good());
}

void TestCryptoVaultEdgeCases() {
  constexpr std::string_view kPassphrase = "prism-vault-deep-edge-pass-2026!#";
  constexpr std::string_view kPlaintext =
      "prism-browser-aes256-gcm-deep-integrity-payload-v1";

  // 1. Standard AES-256-GCM round-trip and randomized salt/IV check.
  const auto env1 = prismd::EncryptAes256Gcm(kPlaintext, kPassphrase);
  PRISM_REQUIRE(env1.has_value());
  PRISM_REQUIRE(env1->salt_hex.size() == 32);
  PRISM_REQUIRE(env1->iv_hex.size() == 24);
  PRISM_REQUIRE(env1->tag_hex.size() == 32);
  PRISM_REQUIRE(env1->ciphertext_hex.size() == kPlaintext.size() * 2);

  const auto dec1 = prismd::DecryptAes256Gcm(*env1, kPassphrase);
  PRISM_REQUIRE(dec1.has_value());
  PRISM_REQUIRE(*dec1 == kPlaintext);

  // Probabilistic encryption produces distinct salt, IV, tag, and ciphertext.
  const auto env2 = prismd::EncryptAes256Gcm(kPlaintext, kPassphrase);
  PRISM_REQUIRE(env2.has_value());
  PRISM_REQUIRE(env2->salt_hex != env1->salt_hex);
  PRISM_REQUIRE(env2->iv_hex != env1->iv_hex);
  PRISM_REQUIRE(env2->tag_hex != env1->tag_hex);
  PRISM_REQUIRE(env2->ciphertext_hex != env1->ciphertext_hex);
  const auto dec2 = prismd::DecryptAes256Gcm(*env2, kPassphrase);
  PRISM_REQUIRE(dec2.has_value());
  PRISM_REQUIRE(*dec2 == kPlaintext);

  // Uppercase hex decoding compatibility.
  {
    prismd::EncryptedEnvelope upper_env = *env1;
    upper_env.salt_hex = ToUpperAscii(upper_env.salt_hex);
    upper_env.iv_hex = ToUpperAscii(upper_env.iv_hex);
    upper_env.tag_hex = ToUpperAscii(upper_env.tag_hex);
    upper_env.ciphertext_hex = ToUpperAscii(upper_env.ciphertext_hex);
    const auto dec_upper = prismd::DecryptAes256Gcm(upper_env, kPassphrase);
    PRISM_REQUIRE(dec_upper.has_value());
    PRISM_REQUIRE(*dec_upper == kPlaintext);
  }

  // 2. Empty payload round-trip & authentication checks.
  {
    const auto empty_env = prismd::EncryptAes256Gcm("", kPassphrase);
    PRISM_REQUIRE(empty_env.has_value());
    PRISM_REQUIRE(empty_env->salt_hex.size() == 32);
    PRISM_REQUIRE(empty_env->iv_hex.size() == 24);
    PRISM_REQUIRE(empty_env->tag_hex.size() == 32);
    PRISM_REQUIRE(empty_env->ciphertext_hex.empty());

    const auto empty_dec = prismd::DecryptAes256Gcm(*empty_env, kPassphrase);
    PRISM_REQUIRE(empty_dec.has_value());
    PRISM_REQUIRE(empty_dec->empty());

    // Tampered tag or wrong passphrase on empty payload must still fail.
    prismd::EncryptedEnvelope empty_bad_tag = *empty_env;
    empty_bad_tag.tag_hex[0] = FlipHexChar(empty_bad_tag.tag_hex[0]);
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(empty_bad_tag, kPassphrase).has_value());
    PRISM_REQUIRE(
        !prismd::DecryptAes256Gcm(*empty_env, "wrong-empty-pass").has_value());

    // Empty passphrase rejected for both encrypt and decrypt.
    PRISM_REQUIRE(!prismd::EncryptAes256Gcm(kPlaintext, "").has_value());
    PRISM_REQUIRE(!prismd::EncryptAes256Gcm("", "").has_value());
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(*env1, "").has_value());
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(*empty_env, "").has_value());
  }

  // 3. Binary payload with embedded NUL bytes and large payload round-trip.
  {
    const std::string binary_pt("bin\0data\x01\x7f\x80\xfe\xff!", 14);
    const auto bin_env = prismd::EncryptAes256Gcm(binary_pt, kPassphrase);
    PRISM_REQUIRE(bin_env.has_value());
    PRISM_REQUIRE(bin_env->ciphertext_hex.size() == binary_pt.size() * 2);
    const auto bin_dec = prismd::DecryptAes256Gcm(*bin_env, kPassphrase);
    PRISM_REQUIRE(bin_dec.has_value());
    PRISM_REQUIRE(bin_dec->size() == binary_pt.size());
    PRISM_REQUIRE(*bin_dec == binary_pt);

    const std::string large_pt(65536, 'Z');
    const auto large_env = prismd::EncryptAes256Gcm(large_pt, kPassphrase);
    PRISM_REQUIRE(large_env.has_value());
    const auto large_dec = prismd::DecryptAes256Gcm(*large_env, kPassphrase);
    PRISM_REQUIRE(large_dec.has_value());
    PRISM_REQUIRE(*large_dec == large_pt);
  }

  // 4. Wrong passphrase rejection (unrelated, case, trailing space, truncated).
  {
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(*env1, "unrelated-passphrase").has_value());
    PRISM_REQUIRE(
        !prismd::DecryptAes256Gcm(*env1, "Prism-vault-deep-edge-pass-2026!#").has_value());
    PRISM_REQUIRE(
        !prismd::DecryptAes256Gcm(*env1, "prism-vault-deep-edge-pass-2026!# ").has_value());
    PRISM_REQUIRE(
        !prismd::DecryptAes256Gcm(*env1, "prism-vault-deep-edge-pass-2026!").has_value());
  }

  // 5. Truncated, extended, and tampered ciphertext/tag/IV/salt rejection.
  {
    for (std::size_t idx :
         {std::size_t{0}, env1->ciphertext_hex.size() / 2,
          env1->ciphertext_hex.size() - 1}) {
      prismd::EncryptedEnvelope tampered = *env1;
      tampered.ciphertext_hex[idx] = FlipHexChar(tampered.ciphertext_hex[idx]);
      PRISM_REQUIRE(!prismd::DecryptAes256Gcm(tampered, kPassphrase).has_value());
    }

    prismd::EncryptedEnvelope trunc_even = *env1;
    trunc_even.ciphertext_hex.resize(trunc_even.ciphertext_hex.size() - 2);
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(trunc_even, kPassphrase).has_value());

    prismd::EncryptedEnvelope trunc_half = *env1;
    trunc_half.ciphertext_hex.resize(
        (trunc_half.ciphertext_hex.size() / 2) & ~std::size_t{1});
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(trunc_half, kPassphrase).has_value());

    prismd::EncryptedEnvelope trunc_odd = *env1;
    trunc_odd.ciphertext_hex.pop_back();
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(trunc_odd, kPassphrase).has_value());

    prismd::EncryptedEnvelope empty_ct = *env1;
    empty_ct.ciphertext_hex.clear();
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(empty_ct, kPassphrase).has_value());

    prismd::EncryptedEnvelope extended_ct = *env1;
    extended_ct.ciphertext_hex += "aa";
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(extended_ct, kPassphrase).has_value());

    for (std::size_t idx : {std::size_t{0}, env1->tag_hex.size() / 2,
                            env1->tag_hex.size() - 1}) {
      prismd::EncryptedEnvelope bad_tag = *env1;
      bad_tag.tag_hex[idx] = FlipHexChar(bad_tag.tag_hex[idx]);
      PRISM_REQUIRE(!prismd::DecryptAes256Gcm(bad_tag, kPassphrase).has_value());
    }

    prismd::EncryptedEnvelope bad_iv = *env1;
    bad_iv.iv_hex[0] = FlipHexChar(bad_iv.iv_hex[0]);
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(bad_iv, kPassphrase).has_value());

    prismd::EncryptedEnvelope bad_salt = *env1;
    bad_salt.salt_hex[0] = FlipHexChar(bad_salt.salt_hex[0]);
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(bad_salt, kPassphrase).has_value());
  }

  // 6. Malformed hex and invalid field length rejection.
  {
    PRISM_REQUIRE(
        !prismd::DecryptAes256Gcm(prismd::EncryptedEnvelope{}, kPassphrase).has_value());

    prismd::EncryptedEnvelope short_salt = *env1;
    short_salt.salt_hex.resize(30);
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(short_salt, kPassphrase).has_value());

    prismd::EncryptedEnvelope long_salt = *env1;
    long_salt.salt_hex += "00";
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(long_salt, kPassphrase).has_value());

    prismd::EncryptedEnvelope short_iv = *env1;
    short_iv.iv_hex.resize(22);
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(short_iv, kPassphrase).has_value());

    prismd::EncryptedEnvelope long_iv = *env1;
    long_iv.iv_hex += "00";
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(long_iv, kPassphrase).has_value());

    prismd::EncryptedEnvelope short_tag = *env1;
    short_tag.tag_hex.resize(30);
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(short_tag, kPassphrase).has_value());

    prismd::EncryptedEnvelope long_tag = *env1;
    long_tag.tag_hex += "00";
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(long_tag, kPassphrase).has_value());

    prismd::EncryptedEnvelope non_hex_salt = *env1;
    non_hex_salt.salt_hex[0] = 'g';
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(non_hex_salt, kPassphrase).has_value());

    prismd::EncryptedEnvelope non_hex_iv = *env1;
    non_hex_iv.iv_hex[1] = 'z';
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(non_hex_iv, kPassphrase).has_value());

    prismd::EncryptedEnvelope non_hex_tag = *env1;
    non_hex_tag.tag_hex[0] = '@';
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(non_hex_tag, kPassphrase).has_value());

    prismd::EncryptedEnvelope non_hex_ct = *env1;
    non_hex_ct.ciphertext_hex[0] = '!';
    PRISM_REQUIRE(!prismd::DecryptAes256Gcm(non_hex_ct, kPassphrase).has_value());
  }

  // 7. SHA-256 file/memory and Base64 helper checks.
  {
    ScopedTempDir tmp("prismd_vault_hash");
    const auto sample_file = tmp.path() / "sample.bin";
    WriteRawFile(sample_file, "abc");
    constexpr std::string_view kSha256Abc =
        "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
    PRISM_REQUIRE(prismd::Sha256Hex("abc") == kSha256Abc);
    PRISM_REQUIRE(prismd::Sha256FileHex(sample_file.string()) == kSha256Abc);

    const auto empty_file = tmp.path() / "empty.bin";
    WriteRawFile(empty_file, "");
    constexpr std::string_view kSha256Empty =
        "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855";
    PRISM_REQUIRE(prismd::Sha256Hex("") == kSha256Empty);
    PRISM_REQUIRE(prismd::Sha256FileHex(empty_file.string()) == kSha256Empty);
    PRISM_REQUIRE(
        prismd::Sha256FileHex((tmp.path() / "does_not_exist.bin").string()).empty());

    PRISM_REQUIRE(prismd::Base64Encode("") == "");
    PRISM_REQUIRE(prismd::Base64Encode("f") == "Zg==");
    PRISM_REQUIRE(prismd::Base64Encode("fo") == "Zm8=");
    PRISM_REQUIRE(prismd::Base64Encode("foo") == "Zm9v");
    PRISM_REQUIRE(prismd::Base64Encode("foobar") == "Zm9vYmFy");
  }
}

void TestSyncBundleEdgeCases() {
  const std::string kPassphrase = "prism-sync-bundle-passphrase-2026!";

  // 1. Clean round-trip export/import with sanitization, engine normalization,
  //    deleted profile exclusion, and persistence verification on reload.
  {
    ScopedTempDir src_dir("prismd_sync_src");
    ScopedTempDir dst_dir("prismd_sync_dst");
    prismd::ProfileStore src_store(src_dir.path());
    prismd::ProfileStore dst_store(dst_dir.path());

    src_store.CreateProfile("Work", "anchor-win11-rtx4070", "chromium");
    src_store.CreateProfile("Ops", "anchor-linux-mesa", "gecko");
    src_store.CreateProfile("Pipe|Name\nCR\r", "anchor|sanitized", "custom-engine");
    const auto deleted = src_store.CreateProfile("DeletedTemp", "anchor-del", "gecko");
    PRISM_REQUIRE(src_store.DeleteProfile(deleted.id));

    const auto exported = prismd::ExportEncryptedProfiles(src_store, kPassphrase);
    PRISM_REQUIRE(exported.ok);
    PRISM_REQUIRE(exported.error.empty());
    PRISM_REQUIRE(exported.profile_count == 3);
    PRISM_REQUIRE(exported.envelope.salt_hex.size() == 32);
    PRISM_REQUIRE(exported.envelope.iv_hex.size() == 24);
    PRISM_REQUIRE(exported.envelope.tag_hex.size() == 32);
    PRISM_REQUIRE(!exported.envelope.ciphertext_hex.empty());

    const auto imported =
        prismd::ImportEncryptedProfiles(dst_store, exported.envelope, kPassphrase);
    PRISM_REQUIRE(imported.ok);
    PRISM_REQUIRE(imported.error.empty());
    PRISM_REQUIRE(imported.imported_count == 3);

    const auto listed = dst_store.ListProfiles();
    PRISM_REQUIRE(listed.size() == 3);
    PRISM_REQUIRE(listed[0].name == "Work");
    PRISM_REQUIRE(listed[0].anchor_id == "anchor-win11-rtx4070");
    PRISM_REQUIRE(listed[0].engine_flavor == "chromium");

    PRISM_REQUIRE(listed[1].name == "Ops");
    PRISM_REQUIRE(listed[1].anchor_id == "anchor-linux-mesa");
    PRISM_REQUIRE(listed[1].engine_flavor == "gecko");

    PRISM_REQUIRE(listed[2].name == "Pipe Name CR ");
    PRISM_REQUIRE(listed[2].anchor_id == "anchor sanitized");
    PRISM_REQUIRE(listed[2].engine_flavor == "chromium");

    // Reopen destination store from disk to verify persistence integrity.
    prismd::ProfileStore reloaded(dst_dir.path());
    const auto reloaded_profiles = reloaded.ListProfiles();
    PRISM_REQUIRE(reloaded_profiles.size() == 3);
    for (std::size_t i = 0; i < 3; ++i) {
      PRISM_REQUIRE(reloaded_profiles[i].id == listed[i].id);
      PRISM_REQUIRE(reloaded_profiles[i].name == listed[i].name);
      PRISM_REQUIRE(reloaded_profiles[i].anchor_id == listed[i].anchor_id);
      PRISM_REQUIRE(reloaded_profiles[i].engine_flavor == listed[i].engine_flavor);
    }

    // 2. Wrong/empty passphrase & tampered/truncated envelopes leave existing
    //    destination store records untouched.
    ScopedTempDir guarded_dir("prismd_sync_guarded");
    prismd::ProfileStore guarded_store(guarded_dir.path());
    const auto existing =
        guarded_store.CreateProfile("Existing", "anchor-keep", "chromium");

    PRISM_REQUIRE(!prismd::ExportEncryptedProfiles(src_store, "").ok);

    const auto wrong_pass = prismd::ImportEncryptedProfiles(
        guarded_store, exported.envelope, "wrong-passphrase");
    PRISM_REQUIRE(!wrong_pass.ok);
    PRISM_REQUIRE(!wrong_pass.error.empty());
    PRISM_REQUIRE(wrong_pass.imported_count == 0);

    const auto empty_pass =
        prismd::ImportEncryptedProfiles(guarded_store, exported.envelope, "");
    PRISM_REQUIRE(!empty_pass.ok);
    PRISM_REQUIRE(empty_pass.imported_count == 0);

    const auto empty_env = prismd::ImportEncryptedProfiles(
        guarded_store, prismd::EncryptedEnvelope{}, kPassphrase);
    PRISM_REQUIRE(!empty_env.ok);
    PRISM_REQUIRE(empty_env.imported_count == 0);

    prismd::EncryptedEnvelope oversize_salt = exported.envelope;
    oversize_salt.salt_hex.assign(66, 'a');
    PRISM_REQUIRE(
        !prismd::ImportEncryptedProfiles(guarded_store, oversize_salt, kPassphrase).ok);

    prismd::EncryptedEnvelope odd_ct = exported.envelope;
    odd_ct.ciphertext_hex.pop_back();
    PRISM_REQUIRE(
        !prismd::ImportEncryptedProfiles(guarded_store, odd_ct, kPassphrase).ok);

    prismd::EncryptedEnvelope trunc_ct = exported.envelope;
    trunc_ct.ciphertext_hex.resize(
        (trunc_ct.ciphertext_hex.size() / 2) & ~std::size_t{1});
    PRISM_REQUIRE(
        !prismd::ImportEncryptedProfiles(guarded_store, trunc_ct, kPassphrase).ok);

    prismd::EncryptedEnvelope flipped_ct = exported.envelope;
    flipped_ct.ciphertext_hex[0] = FlipHexChar(flipped_ct.ciphertext_hex[0]);
    PRISM_REQUIRE(
        !prismd::ImportEncryptedProfiles(guarded_store, flipped_ct, kPassphrase).ok);

    prismd::EncryptedEnvelope flipped_tag = exported.envelope;
    flipped_tag.tag_hex[0] = FlipHexChar(flipped_tag.tag_hex[0]);
    PRISM_REQUIRE(
        !prismd::ImportEncryptedProfiles(guarded_store, flipped_tag, kPassphrase).ok);

    prismd::EncryptedEnvelope flipped_iv = exported.envelope;
    flipped_iv.iv_hex[0] = FlipHexChar(flipped_iv.iv_hex[0]);
    PRISM_REQUIRE(
        !prismd::ImportEncryptedProfiles(guarded_store, flipped_iv, kPassphrase).ok);

    const auto after_failures = guarded_store.ListProfiles();
    PRISM_REQUIRE(after_failures.size() == 1);
    PRISM_REQUIRE(after_failures[0].id == existing.id);
  }

  // 3. Empty store round-trip.
  {
    ScopedTempDir empty_src_dir("prismd_sync_empty_src");
    ScopedTempDir empty_dst_dir("prismd_sync_empty_dst");
    prismd::ProfileStore empty_src(empty_src_dir.path());
    prismd::ProfileStore empty_dst(empty_dst_dir.path());

    const auto exp = prismd::ExportEncryptedProfiles(empty_src, kPassphrase);
    PRISM_REQUIRE(exp.ok);
    PRISM_REQUIRE(exp.profile_count == 0);
    PRISM_REQUIRE(exp.envelope.ciphertext_hex.empty());

    const auto imp =
        prismd::ImportEncryptedProfiles(empty_dst, exp.envelope, kPassphrase);
    PRISM_REQUIRE(imp.ok);
    PRISM_REQUIRE(imp.imported_count == 0);
    PRISM_REQUIRE(empty_dst.ListProfiles().empty());
  }

  // 4. Malformed decrypted payloads rejected atomically (zero partial commits).
  {
    ScopedTempDir atomic_dir("prismd_sync_atomic");
    prismd::ProfileStore atomic_store(atomic_dir.path());
    const auto baseline =
        atomic_store.CreateProfile("Baseline", "anchor-base", "gecko");

    const std::string oversize_field(4097, 'x');
    const std::vector<std::string> bad_payloads = {
        "NoDelimitersAtAll\n",
        "MissingEngine|anchor-1\n",
        "Too|Many|Pipes|chromium\n",
        "|anchor-1|chromium\n",
        "Work||chromium\n",
        "Work|anchor-1|webkit\n",
        "Work|../escape|chromium\n",
        "Work|dir/sub|chromium\n",
        "Work|dir\\sub|chromium\n",
        "Work|.|chromium\n",
        "..|anchor-1|chromium\n",
        ".|anchor-1|chromium\n",
        std::string("Ctrl\x01Name|anchor-1|chromium\n"),
        std::string("Del\x7fName|anchor-1|chromium\n"),
        oversize_field + "|anchor-1|chromium\n",
        "Work|" + oversize_field + "|chromium\n",
        // Valid first record + invalid second record must not commit first record.
        "GoodFirst|anchor-ok|chromium\nBadSecond|anchor-2\n",
    };

    for (const auto& payload : bad_payloads) {
      const auto crafted = prismd::EncryptAes256Gcm(payload, kPassphrase);
      PRISM_REQUIRE(crafted.has_value());
      const auto res =
          prismd::ImportEncryptedProfiles(atomic_store, *crafted, kPassphrase);
      PRISM_REQUIRE(!res.ok);
      PRISM_REQUIRE(!res.error.empty());
      PRISM_REQUIRE(res.imported_count == 0);
      const auto current = atomic_store.ListProfiles();
      PRISM_REQUIRE(current.size() == 1);
      PRISM_REQUIRE(current[0].id == baseline.id);
    }

    // Valid CRLF payload with blank lines succeeds cleanly.
    const std::string crlf_payload =
        "\r\nAlpha|anchor-a|chromium\r\n\r\nBeta|anchor-b|gecko\r\n";
    const auto crlf_env = prismd::EncryptAes256Gcm(crlf_payload, kPassphrase);
    PRISM_REQUIRE(crlf_env.has_value());
    const auto crlf_res =
        prismd::ImportEncryptedProfiles(atomic_store, *crlf_env, kPassphrase);
    PRISM_REQUIRE(crlf_res.ok);
    PRISM_REQUIRE(crlf_res.imported_count == 2);
    PRISM_REQUIRE(atomic_store.ListProfiles().size() == 3);
  }
}

void TestDeviceCaptureEdgeCases() {
  ScopedTempDir cap_dir("prismd_capture_edge");

  const std::string win_gpu =
      "ANGLE (NVIDIA, NVIDIA GeForce RTX 4070 Direct3D11 vs_5_0 ps_5_0, D3D11)";
  const std::string win_ua =
      "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 "
      "(KHTML, like Gecko) Chrome/131.0.0.0 Safari/537.36";
  const std::string mac_gpu = "ANGLE (Apple, Apple M3 Pro, Metal)";
  const std::string mac_ua =
      "Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/537.36 "
      "(KHTML, like Gecko) Chrome/131.0.0.0 Safari/537.36";
  const std::string linux_gpu =
      "ANGLE (Mesa, AMD Radeon RX 7800 XT (radeonsi, navi32), OpenGL 4.6)";
  const std::string linux_ua =
      "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 "
      "(KHTML, like Gecko) Chrome/131.0.0.0 Safari/537.36";
  const std::string android_gpu = "Adreno (TM) 750";
  const std::string android_ua =
      "Mozilla/5.0 (Linux; Android 14; Pixel 8) AppleWebKit/537.36 "
      "(KHTML, like Gecko) Chrome/131.0.0.0 Mobile Safari/537.36";

  {
    prismd::DeviceCaptureStore store(cap_dir.path());
    PRISM_REQUIRE(store.ListCaptures().empty());

    // 1. Unsafe or invalid capture_id rejection.
    const std::vector<std::string> bad_ids = {
        "",
        ".",
        "../escape",
        "cap..01",
        "dir/cap01",
        "dir\\cap01",
        "cap with space",
        "cap$invalid",
        std::string(97, 'a'),
    };
    for (const auto& bad_id : bad_ids) {
      const auto res = store.ImportCapture(
          bad_id, "windows", win_gpu, win_ua, "UTC", "en-US", "{}");
      PRISM_REQUIRE(!res.ok);
      PRISM_REQUIRE(!res.error.empty());
    }

    // 2. Missing required fields and control-byte rejection.
    PRISM_REQUIRE(
        !store.ImportCapture("cap-miss-os", "", win_gpu, win_ua, "UTC", "en-US", "{}").ok);
    PRISM_REQUIRE(
        !store.ImportCapture("cap-miss-gpu", "windows", "", win_ua, "UTC", "en-US", "{}").ok);
    PRISM_REQUIRE(
        !store.ImportCapture("cap-miss-ua", "windows", win_gpu, "", "UTC", "en-US", "{}").ok);
    PRISM_REQUIRE(!store.ImportCapture(
                           "cap-ctrl-tz", "windows", win_gpu, win_ua, "UTC\n", "en-US", "{}")
                       .ok);
    PRISM_REQUIRE(!store.ImportCapture(
                           "cap-ctrl-loc", "windows", win_gpu, win_ua, "UTC", "en\x01US", "{}")
                       .ok);

    // 3. Empty and malformed JSON rejection during ImportCapture.
    const std::string deep_nested = std::string(70, '{') + std::string(70, '}');
    const std::vector<std::string> invalid_jsons = {
        "",
        "   \t\r\n  ",
        "[]",
        "\"just-a-string\"",
        "12345",
        "{\"capture_id\":\"unterminated",
        "{\"a\":[1,2}}",
        "{\"a\":1",
        "{\"a\":1} trailing",
        "{\"a\":\"bad\\xescape\"}",
        "{\"a\":\"bad\\u12z4\"}",
        std::string("{\"a\":\"ctrl\x01byte\"}"),
        deep_nested,
    };
    for (const auto& bad_json : invalid_jsons) {
      const auto res = store.ImportCapture(
          "cap-bad-json", "linux", linux_gpu, linux_ua, "UTC", "en-US", bad_json);
      PRISM_REQUIRE(!res.ok);
      PRISM_REQUIRE(!res.error.empty());
    }

    // 4. Cross-realm hardware contradiction rejection.
    PRISM_REQUIRE(
        !store.ImportCapture("bad-win-metal", "windows", mac_gpu, win_ua, "UTC", "en-US", "{}")
             .ok);
    PRISM_REQUIRE(
        !store.ImportCapture("bad-win-mesa", "windows", linux_gpu, win_ua, "UTC", "en-US", "{}")
             .ok);
    PRISM_REQUIRE(
        !store.ImportCapture("bad-win-adreno", "windows", android_gpu, win_ua, "UTC", "en-US", "{}")
             .ok);
    PRISM_REQUIRE(
        !store.ImportCapture("bad-mac-d3d", "macos", win_gpu, mac_ua, "UTC", "en-US", "{}")
             .ok);
    PRISM_REQUIRE(
        !store.ImportCapture("bad-linux-d3d", "linux", win_gpu, linux_ua, "UTC", "en-US", "{}")
             .ok);
    PRISM_REQUIRE(
        !store.ImportCapture("bad-linux-metal", "linux", mac_gpu, linux_ua, "UTC", "en-US", "{}")
             .ok);
    PRISM_REQUIRE(
        !store.ImportCapture("bad-android-d3d", "android", win_gpu, android_ua, "UTC", "en-US", "{}")
             .ok);
    PRISM_REQUIRE(
        !store.ImportCapture("bad-unknown-os", "freebsd", linux_gpu, linux_ua, "UTC", "en-US", "{}")
             .ok);
    PRISM_REQUIRE(store.ListCaptures().empty());

    // 5. Valid capture ingestion across all four OS families + default timezone/locale.
    const std::string win_json =
        "{\"capture_id\":\"cap-win-01\",\"os_family\":\"windows\","
        "\"gpu_renderer\":\"" +
        win_gpu + "\",\"user_agent\":\"" + win_ua +
        "\",\"timezone\":\"America/New_York\",\"locale\":\"en-US\"}";
    const auto win_res = store.ImportCapture(
        "cap-win-01", "windows", win_gpu, win_ua, "America/New_York", "en-US", win_json);
    PRISM_REQUIRE(win_res.ok);
    PRISM_REQUIRE(win_res.error.empty());
    PRISM_REQUIRE(win_res.record.capture_id == "cap-win-01");
    PRISM_REQUIRE(win_res.record.sha256 == prismd::Sha256Hex(win_json));

    // Empty timezone & locale fall back to "UTC" and "en-US".
    const std::string mac_json =
        "{\"capture_id\":\"cap-mac-01\",\"os_family\":\"macos\","
        "\"gpu_renderer\":\"" +
        mac_gpu + "\",\"user_agent\":\"" + mac_ua +
        "\",\"timezone\":\"UTC\",\"locale\":\"en-US\"}";
    const auto mac_res =
        store.ImportCapture("cap-mac-01", "macos", mac_gpu, mac_ua, "", "", mac_json);
    PRISM_REQUIRE(mac_res.ok);
    PRISM_REQUIRE(mac_res.record.timezone == "UTC");
    PRISM_REQUIRE(mac_res.record.locale == "en-US");
    PRISM_REQUIRE(mac_res.record.sha256 == prismd::Sha256Hex(mac_json));

    const std::string linux_json =
        "{\"capture_id\":\"cap-linux-01\",\"os_family\":\"linux\","
        "\"gpu_renderer\":\"" +
        linux_gpu + "\",\"user_agent\":\"" + linux_ua +
        "\",\"timezone\":\"Europe/Berlin\",\"locale\":\"de-DE\"}";
    PRISM_REQUIRE(store.ImportCapture("cap-linux-01", "linux", linux_gpu, linux_ua,
                                      "Europe/Berlin", "de-DE", linux_json)
                      .ok);

    const std::string android_json =
        "{\"capture_id\":\"cap-android-01\",\"os_family\":\"android\","
        "\"gpu_renderer\":\"" +
        android_gpu + "\",\"user_agent\":\"" + android_ua +
        "\",\"timezone\":\"Asia/Tokyo\",\"locale\":\"ja-JP\"}";
    PRISM_REQUIRE(store.ImportCapture("cap-android-01", "android", android_gpu, android_ua,
                                      "Asia/Tokyo", "ja-JP", android_json)
                      .ok);

    PRISM_REQUIRE(store.ListCaptures().size() == 4);

    // Re-importing the same capture_id replaces the existing record without duplication.
    const std::string win_json_v2 =
        "{\"capture_id\":\"cap-win-01\",\"os_family\":\"windows\","
        "\"gpu_renderer\":\"" +
        win_gpu + "\",\"user_agent\":\"" + win_ua +
        "\",\"timezone\":\"UTC\",\"locale\":\"en-GB\"}";
    const auto win_res_v2 = store.ImportCapture(
        "cap-win-01", "windows", win_gpu, win_ua, "UTC", "en-GB", win_json_v2);
    PRISM_REQUIRE(win_res_v2.ok);
    PRISM_REQUIRE(win_res_v2.record.sha256 == prismd::Sha256Hex(win_json_v2));
    PRISM_REQUIRE(win_res_v2.record.sha256 != win_res.record.sha256);
    PRISM_REQUIRE(store.ListCaptures().size() == 4);
  }

  // 6. Disk reload parsing edge cases: empty JSON, truncated/malformed JSON,
  //    unsafe capture_id, escaped quotes in valid JSON, and non-.json files.
  const auto captures_dir = cap_dir.path() / "captures";
  WriteRawFile(captures_dir / "empty_on_disk.json", "");
  WriteRawFile(captures_dir / "malformed_braces.json", "{{{broken json");
  WriteRawFile(captures_dir / "unterminated_id.json",
               "{\"capture_id\":\"unterminated-value");
  WriteRawFile(captures_dir / "missing_id.json",
               "{\"os_family\":\"windows\",\"gpu_renderer\":\"D3D11\"}");
  WriteRawFile(captures_dir / "unsafe_id.json",
               "{\"capture_id\":\"../traversal\",\"os_family\":\"linux\"}");
  WriteRawFile(captures_dir / "ignored_notes.txt",
               "{\"capture_id\":\"should-not-load\"}");
  WriteRawFile(captures_dir / "escaped_valid.json",
               "{\"capture_id\":\"cap-escaped-01\",\"os_family\":\"linux\","
               "\"gpu_renderer\":\"Mesa \\\"Quoted\\\" GPU\","
               "\"user_agent\":\"Mozilla/5.0\",\"timezone\":\"UTC\",\"locale\":\"en-US\"}");

  prismd::DeviceCaptureStore reloaded(cap_dir.path());
  const auto loaded = reloaded.ListCaptures();
  // Expected valid records on disk: cap-win-01, cap-mac-01, cap-linux-01,
  // cap-android-01, and cap-escaped-01 (empty/malformed/unsafe/.txt skipped).
  PRISM_REQUIRE(loaded.size() == 5);

  std::unordered_set<std::string> ids;
  bool found_escaped = false;
  bool found_win_v2 = false;
  for (const auto& rec : loaded) {
    ids.insert(rec.capture_id);
    PRISM_REQUIRE(rec.sha256.size() == 64);
    if (rec.capture_id == "cap-escaped-01") {
      found_escaped = true;
      PRISM_REQUIRE(rec.gpu_renderer == "Mesa \"Quoted\" GPU");
    }
    if (rec.capture_id == "cap-win-01") {
      found_win_v2 = true;
      PRISM_REQUIRE(rec.locale == "en-GB");
      PRISM_REQUIRE(rec.timezone == "UTC");
    }
  }
  PRISM_REQUIRE(found_escaped);
  PRISM_REQUIRE(found_win_v2);
  PRISM_REQUIRE(ids.count("cap-mac-01") == 1);
  PRISM_REQUIRE(ids.count("cap-linux-01") == 1);
  PRISM_REQUIRE(ids.count("cap-android-01") == 1);
  PRISM_REQUIRE(ids.count("should-not-load") == 0);
  PRISM_REQUIRE(ids.count("../traversal") == 0);
}

void TestProfileStoreEdgeCases() {
  // 1. IsSafeProfileId boundary checks.
  PRISM_REQUIRE(prismd::IsSafeProfileId("prof-0123456789ab"));
  PRISM_REQUIRE(prismd::IsSafeProfileId("alpha_1.2"));
  PRISM_REQUIRE(!prismd::IsSafeProfileId(""));
  PRISM_REQUIRE(!prismd::IsSafeProfileId("."));
  PRISM_REQUIRE(!prismd::IsSafeProfileId(".."));
  PRISM_REQUIRE(!prismd::IsSafeProfileId("../secret"));
  PRISM_REQUIRE(!prismd::IsSafeProfileId("prof..bad"));
  PRISM_REQUIRE(!prismd::IsSafeProfileId("a/b"));
  PRISM_REQUIRE(!prismd::IsSafeProfileId("a\\b"));
  PRISM_REQUIRE(!prismd::IsSafeProfileId(std::string("prof\x01")));
  PRISM_REQUIRE(!prismd::IsSafeProfileId(std::string("prof\x7f")));
  PRISM_REQUIRE(!prismd::IsSafeProfileId(std::string("prof\0id", 7)));

  // 2. Store isolation between independent data directories.
  ScopedTempDir dir_a("prismd_store_a");
  ScopedTempDir dir_b("prismd_store_b");
  {
    prismd::ProfileStore store_a(dir_a.path());
    prismd::ProfileStore store_b(dir_b.path());

    const auto p_a1 = store_a.CreateProfile("Alpha", "anchor-a", "chromium");
    const auto p_b1 = store_b.CreateProfile("Beta", "anchor-b", "gecko");

    PRISM_REQUIRE(store_a.ListProfiles().size() == 1);
    PRISM_REQUIRE(store_b.ListProfiles().size() == 1);
    PRISM_REQUIRE(store_a.GetProfile(p_a1.id).has_value());
    PRISM_REQUIRE(!store_a.GetProfile(p_b1.id).has_value());
    PRISM_REQUIRE(!store_b.GetProfile(p_a1.id).has_value());
    PRISM_REQUIRE(!store_b.DeleteProfile(p_a1.id));
    PRISM_REQUIRE(store_a.GetProfile(p_a1.id).has_value());
  }

  // 3. Duplicate name/anchor unique ID generation, defaults, missing/invalid IDs,
  //    and soft-delete idempotency.
  ScopedTempDir main_dir("prismd_store_main");
  std::string surviving_id;
  std::string deleted_id;
  std::string sanitized_id;
  {
    prismd::ProfileStore store(main_dir.path());

    // Empty name & anchor defaults, unknown engine normalized to chromium.
    const auto def_prof = store.CreateProfile("", "", "unknown-engine");
    PRISM_REQUIRE(def_prof.name == "Unnamed Profile");
    PRISM_REQUIRE(def_prof.anchor_id == "windows-11-rtx3060");
    PRISM_REQUIRE(def_prof.engine_flavor == "chromium");
    PRISM_REQUIRE(!def_prof.created_at.empty());

    // Identical inputs yield distinct IDs via monotonic sequence counter.
    const auto dup1 = store.CreateProfile("SameName", "same-anchor", "gecko");
    const auto dup2 = store.CreateProfile("SameName", "same-anchor", "gecko");
    const auto dup3 = store.CreateProfile("SameName", "same-anchor", "gecko");
    PRISM_REQUIRE(dup1.id != dup2.id);
    PRISM_REQUIRE(dup2.id != dup3.id);
    PRISM_REQUIRE(dup1.id != dup3.id);
    surviving_id = dup1.id;
    deleted_id = dup2.id;

    // Tab/newline/CR characters are sanitized on persistence without breaking TSV.
    const auto dirty =
        store.CreateProfile("Tab\tNew\nRet\rName", "anc\t1\n", "chromium");
    sanitized_id = dirty.id;

    PRISM_REQUIRE(store.ListProfiles().size() == 5);

    // Missing and unsafe ID lookups/deletions fail cleanly.
    PRISM_REQUIRE(!store.GetProfile("prof-does-not-exist").has_value());
    PRISM_REQUIRE(!store.GetProfile("../outside").has_value());
    PRISM_REQUIRE(!store.GetProfile("").has_value());
    PRISM_REQUIRE(!store.DeleteProfile("prof-does-not-exist"));
    PRISM_REQUIRE(!store.DeleteProfile("../outside"));
    PRISM_REQUIRE(!store.DeleteProfile(""));

    // Soft-delete succeeds once, hides record, and is idempotent (false on repeat).
    PRISM_REQUIRE(store.DeleteProfile(deleted_id));
    PRISM_REQUIRE(!store.GetProfile(deleted_id).has_value());
    PRISM_REQUIRE(!store.DeleteProfile(deleted_id));
    PRISM_REQUIRE(store.ListProfiles().size() == 4);
  }

  // 4. Persistence integrity across reload, malformed WAL row tolerance,
  //    and post-reload sequence uniqueness.
  {
    const auto wal_path = main_dir.path() / "profiles.wal.tsv";
    {
      std::ofstream append_wal(wal_path, std::ios::app);
      PRISM_REQUIRE(append_wal.good());
      append_wal << "\n";
      append_wal << "corrupt-line-with-too-few-columns\tNameOnly\n";
      append_wal << "../unsafe-id\tEvil\tanchor\tchromium\t2026-01-01T00:00:00Z\t0\n";
      append_wal << ".\tDotId\tanchor\tchromium\t2026-01-01T00:00:00Z\t0\n";
    }

    prismd::ProfileStore reloaded(main_dir.path());
    const auto list = reloaded.ListProfiles();
    PRISM_REQUIRE(list.size() == 4);
    PRISM_REQUIRE(reloaded.GetProfile(surviving_id).has_value());
    PRISM_REQUIRE(!reloaded.GetProfile(deleted_id).has_value());

    const auto loaded_dirty = reloaded.GetProfile(sanitized_id);
    PRISM_REQUIRE(loaded_dirty.has_value());
    PRISM_REQUIRE(loaded_dirty->name == "Tab New Ret Name");
    PRISM_REQUIRE(loaded_dirty->anchor_id == "anc 1 ");

    // Creating another identical profile after reload must not collide with prior IDs.
    const auto post_reload_dup =
        reloaded.CreateProfile("SameName", "same-anchor", "gecko");
    PRISM_REQUIRE(post_reload_dup.id != surviving_id);
    PRISM_REQUIRE(post_reload_dup.id != deleted_id);
    PRISM_REQUIRE(reloaded.ListProfiles().size() == 5);
  }

  // 5. Engine registration, deduplication, persistence, and SHA-256 tamper detection.
  {
    ScopedTempDir eng_dir("prismd_store_engines");
    const auto bin_chromium = eng_dir.path() / "prism-chromium";
    const auto bin_gecko = eng_dir.path() / "prism-gecko";
    WriteRawFile(bin_chromium, "chromium-engine-binary-v1");
    WriteRawFile(bin_gecko, "gecko-engine-binary-v1");

    {
      prismd::ProfileStore store(eng_dir.path());
      // Reject invalid engine flavor, insufficient modules, or missing binary.
      PRISM_REQUIRE(
          !store.RegisterEngine("webkit", "1.0.0", bin_chromium.string(), 35));
      PRISM_REQUIRE(
          !store.RegisterEngine("chromium", "131.0", bin_chromium.string(), 34));
      PRISM_REQUIRE(!store.RegisterEngine(
          "chromium", "131.0", (eng_dir.path() / "missing-bin").string(), 35));
      PRISM_REQUIRE(store.ListEngines().empty());

      // Register valid chromium & gecko binaries.
      PRISM_REQUIRE(
          store.RegisterEngine("chromium", "131.0", bin_chromium.string(), 35));
      PRISM_REQUIRE(
          store.RegisterEngine("gecko", "133.0", bin_gecko.string(), 40));
      PRISM_REQUIRE(store.ListEngines().size() == 2);
      PRISM_REQUIRE(store.VerifyEngineIntegrity("chromium", "131.0"));
      PRISM_REQUIRE(store.VerifyEngineIntegrity("gecko", "133.0"));
      PRISM_REQUIRE(!store.VerifyEngineIntegrity("chromium", "999.0"));

      // Re-registering same (engine, version) updates hash in place without duplicate.
      WriteRawFile(bin_chromium, "chromium-engine-binary-v2-updated");
      PRISM_REQUIRE(!store.VerifyEngineIntegrity("chromium", "131.0"));
      PRISM_REQUIRE(
          store.RegisterEngine("chromium", "131.0", bin_chromium.string(), 38));
      PRISM_REQUIRE(store.ListEngines().size() == 2);
      PRISM_REQUIRE(store.VerifyEngineIntegrity("chromium", "131.0"));
    }

    // Reload engine registry and verify integrity + tamper/removal detection.
    prismd::ProfileStore reloaded(eng_dir.path());
    PRISM_REQUIRE(reloaded.ListEngines().size() == 2);
    PRISM_REQUIRE(reloaded.VerifyEngineIntegrity("chromium", "131.0"));
    PRISM_REQUIRE(reloaded.VerifyEngineIntegrity("gecko", "133.0"));

    WriteRawFile(bin_gecko, "tampered-gecko-binary");
    PRISM_REQUIRE(!reloaded.VerifyEngineIntegrity("gecko", "133.0"));

    std::error_code ec;
    std::filesystem::remove(bin_chromium, ec);
    PRISM_REQUIRE(!ec);
    PRISM_REQUIRE(!reloaded.VerifyEngineIntegrity("chromium", "131.0"));
  }
}

}  // namespace

int main() {
  TestCryptoVaultEdgeCases();
  TestSyncBundleEdgeCases();
  TestDeviceCaptureEdgeCases();
  TestProfileStoreEdgeCases();
  std::cout
      << R"({"suite":"prismd_vault_sync_and_capture_edge_cases","status":"PASS"})"
      << '\n';
  return 0;
}
