// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0

#include "profile_store.h"
#include "crypto_vault.h"

#include "platform_compat.h"

#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <sstream>

namespace prismd {

bool IsSafeProfileId(const std::string& id) {
  if (id.empty() || id.size() > kMaxProfileIdBytes || id == ".") return false;
  if (id.find("..") != std::string::npos) return false;
  for (char c : id) {
    const auto uc = static_cast<unsigned char>(c);
    if (c == '/' || c == '\\' || uc < 0x20 || uc == 0x7f) {
      return false;
    }
  }
  return true;
}

namespace {

constexpr std::size_t kMaxWalLineBytes = 8192;

std::string NowIsoUtc() {
  auto now = std::chrono::system_clock::now();
  std::time_t tt = std::chrono::system_clock::to_time_t(now);
  std::tm gmt{};
  (void)prismd::platform::GmTimeUtc(tt, &gmt);
  char buf[80];
  std::snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:%02dZ",
                gmt.tm_year + 1900, gmt.tm_mon + 1, gmt.tm_mday,
                gmt.tm_hour, gmt.tm_min, gmt.tm_sec);
  return std::string(buf);
}

bool HasControlBytes(const std::string& s) {
  for (char c : s) {
    const auto uc = static_cast<unsigned char>(c);
    if (uc < 0x20 || uc == 0x7f) return true;
  }
  return false;
}

std::string ClampField(const std::string& s, std::size_t max_bytes) {
  if (s.size() <= max_bytes) return s;
  return s.substr(0, max_bytes);
}

std::string SanitizeField(const std::string& s, std::size_t max_bytes) {
  const std::size_t limit = (s.size() < max_bytes) ? s.size() : max_bytes;
  std::string out;
  out.reserve(limit);
  for (std::size_t i = 0; i < limit; ++i) {
    const unsigned char uc = static_cast<unsigned char>(s[i]);
    if (uc < 0x20 || uc == 0x7f) {
      out.push_back(' ');
    } else {
      out.push_back(s[i]);
    }
  }
  return out;
}

std::string EscapeJsonString(const std::string& input) {
  std::string out;
  out.reserve(input.size() + 8);
  for (char c : input) {
    const auto uc = static_cast<unsigned char>(c);
    switch (c) {
      case '"':
        out += "\\\"";
        break;
      case '\\':
        out += "\\\\";
        break;
      case '\b':
        out += "\\b";
        break;
      case '\f':
        out += "\\f";
        break;
      case '\n':
        out += "\\n";
        break;
      case '\r':
        out += "\\r";
        break;
      case '\t':
        out += "\\t";
        break;
      default:
        if (uc < 0x20 || uc == 0x7f) {
          char buf[8];
          std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned int>(uc));
          out += buf;
        } else {
          out.push_back(c);
        }
        break;
    }
  }
  return out;
}

bool IsPathWithinDir(const std::filesystem::path& target,
                     const std::filesystem::path& base_dir) {
  std::error_code ec;
  auto norm_base = std::filesystem::weakly_canonical(base_dir, ec);
  if (ec) norm_base = base_dir.lexically_normal();
  ec.clear();
  auto norm_target = std::filesystem::weakly_canonical(target, ec);
  if (ec) norm_target = target.lexically_normal();
  auto rel = norm_target.lexically_relative(norm_base);
  if (rel.empty() || rel == ".") return false;
  for (const auto& part : rel) {
    if (part == "..") return false;
  }
  return true;
}

bool IsRegularNonSymlink(const std::filesystem::path& p) {
  std::error_code ec;
  const auto status = std::filesystem::symlink_status(p, ec);
  if (ec) return false;
  return !std::filesystem::is_symlink(status) && std::filesystem::is_regular_file(status);
}

void AtomicWriteFile(const std::filesystem::path& target,
                     const std::filesystem::path& base_dir,
                     const std::string& content) {
  if (!IsPathWithinDir(target, base_dir)) return;
  auto tmp = target;
  tmp += ".tmp";
  if (!IsPathWithinDir(tmp, base_dir)) return;
  (void)prismd::platform::WriteFileDurable(tmp, target, content, false);
}

bool ParsePositiveInt(const std::string& text, int& out) {
  if (text.empty()) return false;
  char* endptr = nullptr;
  errno = 0;
  const long val = std::strtol(text.c_str(), &endptr, 10);
  if (errno != 0 || endptr == text.c_str() || *endptr != '\0') return false;
  if (val < 0 || val > std::numeric_limits<int>::max()) return false;
  out = static_cast<int>(val);
  return true;
}

}  // namespace

std::string ProfileRecordToJson(const ProfileRecord& record) {
  std::ostringstream out;
  out << "{\"id\":\"" << EscapeJsonString(record.id)
      << "\",\"name\":\"" << EscapeJsonString(record.name)
      << "\",\"anchor_id\":\"" << EscapeJsonString(record.anchor_id)
      << "\",\"engine_flavor\":\"" << EscapeJsonString(record.engine_flavor)
      << "\",\"created_at\":\"" << EscapeJsonString(record.created_at)
      << "\",\"deleted\":" << (record.deleted ? "true" : "false") << "}";
  return out.str();
}

ProfileStore::ProfileStore(std::filesystem::path data_dir)
    : data_dir_(std::move(data_dir)),
      profiles_file_(data_dir_ / "profiles.wal.tsv"),
      engines_file_(data_dir_ / "engines.wal.tsv") {
  std::error_code ec;
  std::filesystem::create_directories(data_dir_, ec);
  std::lock_guard<std::mutex> lock(mu_);
  LoadLocked();
}

void ProfileStore::LoadLocked() {
  profiles_.clear();
  engines_.clear();
  if (IsPathWithinDir(profiles_file_, data_dir_) &&
      IsRegularNonSymlink(profiles_file_)) {
    std::ifstream in(profiles_file_);
    std::string line;
    while (std::getline(in, line)) {
      if (line.empty() || line.size() > kMaxWalLineBytes) continue;
      std::stringstream ss(line);
      ProfileRecord rec;
      std::string del_flag;
      if (std::getline(ss, rec.id, '\t') &&
          std::getline(ss, rec.name, '\t') &&
          std::getline(ss, rec.anchor_id, '\t') &&
          std::getline(ss, rec.engine_flavor, '\t') &&
          std::getline(ss, rec.created_at, '\t') &&
          std::getline(ss, del_flag, '\t')) {
        if (!IsSafeProfileId(rec.id)) continue;
        rec.name = ClampField(rec.name, kMaxProfileNameBytes);
        rec.anchor_id = ClampField(rec.anchor_id, kMaxProfileAnchorIdBytes);
        rec.deleted = (del_flag == "1");
        profiles_.push_back(std::move(rec));
        ++next_seq_;
      }
    }
  }
  if (IsPathWithinDir(engines_file_, data_dir_) &&
      IsRegularNonSymlink(engines_file_)) {
    std::ifstream in(engines_file_);
    std::string line;
    while (std::getline(in, line)) {
      if (line.empty() || line.size() > kMaxWalLineBytes) continue;
      std::stringstream ss(line);
      RegisteredEngine eng;
      std::string mods;
      if (std::getline(ss, eng.engine, '\t') &&
          std::getline(ss, eng.version, '\t') &&
          std::getline(ss, eng.binary_path, '\t') &&
          std::getline(ss, eng.sha256, '\t') &&
          std::getline(ss, mods, '\t')) {
        if (HasControlBytes(eng.engine) || HasControlBytes(eng.version) ||
            HasControlBytes(eng.binary_path) || HasControlBytes(eng.sha256)) {
          continue;
        }
        if (eng.version.size() > kMaxEngineVersionBytes ||
            eng.binary_path.size() > kMaxEngineBinaryPathBytes) {
          continue;
        }
        int parsed_mods = 0;
        if (!ParsePositiveInt(mods, parsed_mods)) continue;
        eng.cpp_modules = parsed_mods;
        engines_.push_back(std::move(eng));
      }
    }
  }
}

void ProfileStore::PersistLocked() const {
  std::ostringstream pss;
  for (const auto& r : profiles_) {
    if (!IsSafeProfileId(r.id)) continue;
    pss << SanitizeField(r.id, kMaxProfileIdBytes) << '\t'
        << SanitizeField(r.name, kMaxProfileNameBytes) << '\t'
        << SanitizeField(r.anchor_id, kMaxProfileAnchorIdBytes) << '\t'
        << SanitizeField(r.engine_flavor, 32) << '\t'
        << SanitizeField(r.created_at, 64) << '\t'
        << (r.deleted ? "1" : "0") << '\n';
  }
  AtomicWriteFile(profiles_file_, data_dir_, pss.str());

  std::ostringstream ess;
  for (const auto& e : engines_) {
    ess << SanitizeField(e.engine, 32) << '\t'
        << SanitizeField(e.version, kMaxEngineVersionBytes) << '\t'
        << SanitizeField(e.binary_path, kMaxEngineBinaryPathBytes) << '\t'
        << SanitizeField(e.sha256, 64) << '\t'
        << e.cpp_modules << '\n';
  }
  AtomicWriteFile(engines_file_, data_dir_, ess.str());
}

ProfileRecord ProfileStore::CreateProfile(const std::string& name,
                                          const std::string& anchor_id,
                                          const std::string& engine_flavor) {
  std::lock_guard<std::mutex> lock(mu_);
  const std::string bounded_name = ClampField(name, kMaxProfileNameBytes);
  const std::string bounded_anchor = ClampField(anchor_id, kMaxProfileAnchorIdBytes);

  ProfileRecord rec;
  std::string seed = bounded_name + ":" + bounded_anchor + ":" + std::to_string(next_seq_++);
  rec.id = "prof-" + Sha256Hex(seed).substr(0, 12);
  rec.name = bounded_name.empty() ? "Unnamed Profile" : bounded_name;
  rec.anchor_id = bounded_anchor.empty() ? "windows-11-rtx3060" : bounded_anchor;
  rec.engine_flavor = (engine_flavor == "gecko") ? "gecko" : "chromium";
  rec.created_at = NowIsoUtc();
  rec.deleted = false;
  if (!IsSafeProfileId(rec.id)) {
    return rec;
  }
  profiles_.push_back(rec);
  PersistLocked();
  return rec;
}

std::vector<ProfileRecord> ProfileStore::ListProfiles() const {
  std::lock_guard<std::mutex> lock(mu_);
  std::vector<ProfileRecord> out;
  for (const auto& r : profiles_) {
    if (!r.deleted && IsSafeProfileId(r.id)) out.push_back(r);
  }
  return out;
}

std::optional<ProfileRecord> ProfileStore::GetProfile(const std::string& id) const {
  if (!IsSafeProfileId(id)) return std::nullopt;
  std::lock_guard<std::mutex> lock(mu_);
  for (const auto& r : profiles_) {
    if (!r.deleted && r.id == id) return r;
  }
  return std::nullopt;
}

bool ProfileStore::DeleteProfile(const std::string& id) {
  if (!IsSafeProfileId(id)) return false;
  std::lock_guard<std::mutex> lock(mu_);
  for (auto& r : profiles_) {
    if (!r.deleted && r.id == id) {
      r.deleted = true;
      PersistLocked();
      return true;
    }
  }
  return false;
}

bool ProfileStore::RegisterEngine(const std::string& engine,
                                  const std::string& version,
                                  const std::string& binary_path,
                                  int cpp_modules) {
  if ((engine != "chromium" && engine != "gecko") || cpp_modules < 35) return false;
  if (version.empty() || version.size() > kMaxEngineVersionBytes || HasControlBytes(version)) {
    return false;
  }
  if (binary_path.empty() || binary_path.size() > kMaxEngineBinaryPathBytes ||
      HasControlBytes(binary_path)) {
    return false;
  }
  std::error_code ec;
  if (!std::filesystem::is_regular_file(binary_path, ec) || ec) return false;
  std::string digest = Sha256FileHex(binary_path);
  if (digest.size() != 64) return false;
  std::lock_guard<std::mutex> lock(mu_);
  for (auto& e : engines_) {
    if (e.engine == engine && e.version == version) {
      e.binary_path = binary_path;
      e.sha256 = digest;
      e.cpp_modules = cpp_modules;
      PersistLocked();
      return true;
    }
  }
  engines_.push_back({engine, version, binary_path, digest, cpp_modules});
  PersistLocked();
  return true;
}

std::vector<RegisteredEngine> ProfileStore::ListEngines() const {
  std::lock_guard<std::mutex> lock(mu_);
  return engines_;
}

bool ProfileStore::VerifyEngineIntegrity(const std::string& engine,
                                         const std::string& version) const {
  std::lock_guard<std::mutex> lock(mu_);
  for (const auto& e : engines_) {
    if (e.engine == engine && e.version == version) {
      std::error_code ec;
      if (!std::filesystem::is_regular_file(e.binary_path, ec) || ec) return false;
      return Sha256FileHex(e.binary_path) == e.sha256;
    }
  }
  return false;
}

}  // namespace prismd
