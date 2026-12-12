// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Crash-Safe Atomic Profile Snapshot Store with SHA-256 Verification

#include "profile_snapshot.h"

#include "platform_compat.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <sstream>
#include <string_view>
#include <system_error>
#include <utility>

#include "crypto_vault.h"

namespace prismd {

bool IsSafeSnapshotId(const std::string& id) {
  if (id.empty() || id == "." || id.find("..") != std::string::npos) {
    return false;
  }
  for (char raw_c : id) {
    const unsigned char c = static_cast<unsigned char>(raw_c);
    if (c == '/' || c == '\\' || c < 0x20 || c == 0x7F) {
      return false;
    }
    const bool allowed =
        (std::isalnum(c) != 0) || c == '-' || c == '_' || c == '.';
    if (!allowed) {
      return false;
    }
  }
  return true;
}

namespace {

struct ParsedSnapshot {
  SnapshotRecord record;
  ProfileRecord profile;
};

std::string NowIsoUtc() {
  const auto now = std::chrono::system_clock::now();
  const std::time_t tt = std::chrono::system_clock::to_time_t(now);
  std::tm gmt{};
  (void)prismd::platform::GmTimeUtc(tt, &gmt);
  char buf[80];
  std::snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:%02dZ",
                gmt.tm_year + 1900, gmt.tm_mon + 1, gmt.tm_mday,
                gmt.tm_hour, gmt.tm_min, gmt.tm_sec);
  return std::string(buf);
}

bool IsPathWithinRoot(const std::filesystem::path& root,
                      const std::filesystem::path& candidate) {
  std::error_code ec;
  const std::filesystem::path canon_root =
      std::filesystem::weakly_canonical(root, ec);
  if (ec || canon_root.empty()) {
    return false;
  }
  const std::filesystem::path canon_candidate =
      std::filesystem::weakly_canonical(candidate, ec);
  if (ec || canon_candidate.empty()) {
    return false;
  }
  const std::filesystem::path rel =
      canon_candidate.lexically_relative(canon_root);
  if (rel.empty() || !rel.is_relative() || rel == ".") {
    return false;
  }
  const auto first = rel.begin();
  if (first == rel.end() || *first == "..") {
    return false;
  }
  return true;
}

std::optional<std::filesystem::path> ResolveProfileDir(
    const std::filesystem::path& snapshots_dir, const std::string& profile_id) {
  if (!IsSafeSnapshotId(profile_id)) {
    return std::nullopt;
  }
  const std::filesystem::path profile_dir = snapshots_dir / profile_id;
  if (!IsPathWithinRoot(snapshots_dir, profile_dir)) {
    return std::nullopt;
  }
  std::error_code sym_ec;
  if (std::filesystem::is_symlink(profile_dir, sym_ec)) {
    return std::nullopt;
  }
  return profile_dir;
}

std::optional<std::filesystem::path> ResolveSnapshotPath(
    const std::filesystem::path& snapshots_dir, const std::string& profile_id,
    const std::string& snapshot_id) {
  if (!IsSafeSnapshotId(snapshot_id)) {
    return std::nullopt;
  }
  const auto profile_dir = ResolveProfileDir(snapshots_dir, profile_id);
  if (!profile_dir.has_value()) {
    return std::nullopt;
  }
  const std::filesystem::path target_path =
      *profile_dir / (snapshot_id + ".json");
  if (!IsPathWithinRoot(snapshots_dir, target_path) ||
      !IsPathWithinRoot(*profile_dir, target_path)) {
    return std::nullopt;
  }
  std::error_code sym_ec;
  if (std::filesystem::is_symlink(target_path, sym_ec)) {
    return std::nullopt;
  }
  return target_path;
}

[[maybe_unused]] void SafeRemoveWithinRoot(const std::filesystem::path& root,
                          const std::filesystem::path& path) {
  if (!IsPathWithinRoot(root, path)) {
    return;
  }
  std::error_code sym_ec;
  if (std::filesystem::is_symlink(path, sym_ec)) {
    return;
  }
  std::error_code rm_ec;
  std::filesystem::remove(path, rm_ec);
}

bool IsLowerHex64(std::string_view value) {
  if (value.size() != 64) {
    return false;
  }
  for (char raw_c : value) {
    const unsigned char c = static_cast<unsigned char>(raw_c);
    const bool is_hex = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
    if (!is_hex) {
      return false;
    }
  }
  return true;
}

std::string JsonEscape(std::string_view input) {
  std::string out;
  out.reserve(input.size() + 8);
  for (char raw_c : input) {
    const unsigned char c = static_cast<unsigned char>(raw_c);
    switch (c) {
      case '"':
        out.append("\\\"");
        break;
      case '\\':
        out.append("\\\\");
        break;
      case '\b':
        out.append("\\b");
        break;
      case '\f':
        out.append("\\f");
        break;
      case '\n':
        out.append("\\n");
        break;
      case '\r':
        out.append("\\r");
        break;
      case '\t':
        out.append("\\t");
        break;
      default:
        if (c < 0x20) {
          char buf[8];
          std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned>(c));
          out.append(buf);
        } else {
          out.push_back(static_cast<char>(c));
        }
        break;
    }
  }
  return out;
}

std::string BuildCanonicalPayload(const std::string& snapshot_id,
                                  const std::string& profile_id,
                                  const std::string& label,
                                  const std::string& created_at,
                                  const ProfileRecord& profile) {
  std::ostringstream os;
  os << "{\n"
     << "  \"snapshot_id\": \"" << JsonEscape(snapshot_id) << "\",\n"
     << "  \"profile_id\": \"" << JsonEscape(profile_id) << "\",\n"
     << "  \"label\": \"" << JsonEscape(label) << "\",\n"
     << "  \"created_at\": \"" << JsonEscape(created_at) << "\",\n"
     << "  \"profile\": {\n"
     << "    \"id\": \"" << JsonEscape(profile.id) << "\",\n"
     << "    \"name\": \"" << JsonEscape(profile.name) << "\",\n"
     << "    \"anchor_id\": \"" << JsonEscape(profile.anchor_id) << "\",\n"
     << "    \"engine_flavor\": \"" << JsonEscape(profile.engine_flavor) << "\",\n"
     << "    \"created_at\": \"" << JsonEscape(profile.created_at) << "\",\n"
     << "    \"deleted\": " << (profile.deleted ? "true" : "false") << "\n"
     << "  }\n"
     << "}";
  return os.str();
}

std::string BuildSnapshotJson(const SnapshotRecord& record,
                              const ProfileRecord& profile) {
  std::ostringstream os;
  os << "{\n"
     << "  \"snapshot_id\": \"" << JsonEscape(record.snapshot_id) << "\",\n"
     << "  \"profile_id\": \"" << JsonEscape(record.profile_id) << "\",\n"
     << "  \"label\": \"" << JsonEscape(record.label) << "\",\n"
     << "  \"created_at\": \"" << JsonEscape(record.created_at) << "\",\n"
     << "  \"profile\": {\n"
     << "    \"id\": \"" << JsonEscape(profile.id) << "\",\n"
     << "    \"name\": \"" << JsonEscape(profile.name) << "\",\n"
     << "    \"anchor_id\": \"" << JsonEscape(profile.anchor_id) << "\",\n"
     << "    \"engine_flavor\": \"" << JsonEscape(profile.engine_flavor) << "\",\n"
     << "    \"created_at\": \"" << JsonEscape(profile.created_at) << "\",\n"
     << "    \"deleted\": " << (profile.deleted ? "true" : "false") << "\n"
     << "  },\n"
     << "  \"sha256\": \"" << JsonEscape(record.sha256) << "\"\n"
     << "}\n";
  return os.str();
}

void AppendUtf8(uint32_t cp, std::string& out) {
  if (cp <= 0x7F) {
    out.push_back(static_cast<char>(cp));
  } else if (cp <= 0x7FF) {
    out.push_back(static_cast<char>(0xC0 | ((cp >> 6) & 0x1F)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  } else if (cp <= 0xFFFF) {
    out.push_back(static_cast<char>(0xE0 | ((cp >> 12) & 0x0F)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  } else if (cp <= 0x10FFFF) {
    out.push_back(static_cast<char>(0xF0 | ((cp >> 18) & 0x07)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  }
}

class JsonReader {
 public:
  explicit JsonReader(std::string_view src) : src_(src) {}

  void SkipWhitespace() {
    while (pos_ < src_.size()) {
      const char c = src_[pos_];
      if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
        ++pos_;
      } else {
        break;
      }
    }
  }

  bool AtEnd() const { return pos_ >= src_.size(); }

  bool ConsumeChar(char expected) {
    SkipWhitespace();
    if (pos_ >= src_.size() || src_[pos_] != expected) {
      return false;
    }
    ++pos_;
    return true;
  }

  bool PeekChar(char expected) {
    SkipWhitespace();
    return pos_ < src_.size() && src_[pos_] == expected;
  }

  bool ParseHex4(uint32_t& out) {
    if (pos_ + 4 > src_.size()) {
      return false;
    }
    uint32_t val = 0;
    for (int i = 0; i < 4; ++i) {
      const char c = src_[pos_++];
      val <<= 4;
      if (c >= '0' && c <= '9') {
        val |= static_cast<uint32_t>(c - '0');
      } else if (c >= 'a' && c <= 'f') {
        val |= static_cast<uint32_t>(10 + (c - 'a'));
      } else if (c >= 'A' && c <= 'F') {
        val |= static_cast<uint32_t>(10 + (c - 'A'));
      } else {
        return false;
      }
    }
    out = val;
    return true;
  }

  bool ParseString(std::string& out) {
    if (!ConsumeChar('"')) {
      return false;
    }
    out.clear();
    while (pos_ < src_.size()) {
      const char c = src_[pos_++];
      if (c == '"') {
        return true;
      }
      if (static_cast<unsigned char>(c) < 0x20) {
        return false;
      }
      if (c != '\\') {
        out.push_back(c);
        continue;
      }
      if (pos_ >= src_.size()) {
        return false;
      }
      const char esc = src_[pos_++];
      switch (esc) {
        case '"':
          out.push_back('"');
          break;
        case '\\':
          out.push_back('\\');
          break;
        case '/':
          out.push_back('/');
          break;
        case 'b':
          out.push_back('\b');
          break;
        case 'f':
          out.push_back('\f');
          break;
        case 'n':
          out.push_back('\n');
          break;
        case 'r':
          out.push_back('\r');
          break;
        case 't':
          out.push_back('\t');
          break;
        case 'u': {
          uint32_t cp = 0;
          if (!ParseHex4(cp)) {
            return false;
          }
          if (cp >= 0xD800 && cp <= 0xDBFF) {
            if (pos_ + 2 > src_.size() || src_[pos_] != '\\' ||
                src_[pos_ + 1] != 'u') {
              return false;
            }
            pos_ += 2;
            uint32_t low = 0;
            if (!ParseHex4(low) || low < 0xDC00 || low > 0xDFFF) {
              return false;
            }
            cp = 0x10000 + (((cp - 0xD800) << 10) | (low - 0xDC00));
          } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
            return false;
          }
          AppendUtf8(cp, out);
          break;
        }
        default:
          return false;
      }
    }
    return false;
  }

  bool ParseBool(bool& out) {
    SkipWhitespace();
    if (src_.substr(pos_, 4) == "true") {
      pos_ += 4;
      out = true;
      return true;
    }
    if (src_.substr(pos_, 5) == "false") {
      pos_ += 5;
      out = false;
      return true;
    }
    return false;
  }

 private:
  std::string_view src_;
  std::size_t pos_ = 0;
};

bool ParseProfileObject(JsonReader& reader, ProfileRecord& profile) {
  if (!reader.ConsumeChar('{')) {
    return false;
  }

  bool has_id = false;
  bool has_name = false;
  bool has_anchor_id = false;
  bool has_engine_flavor = false;
  bool has_created_at = false;
  bool has_deleted = false;

  if (reader.PeekChar('}')) {
    return false;
  }

  while (true) {
    std::string key;
    if (!reader.ParseString(key) || !reader.ConsumeChar(':')) {
      return false;
    }

    if (key == "id") {
      if (has_id || !reader.ParseString(profile.id)) return false;
      has_id = true;
    } else if (key == "name") {
      if (has_name || !reader.ParseString(profile.name)) return false;
      has_name = true;
    } else if (key == "anchor_id") {
      if (has_anchor_id || !reader.ParseString(profile.anchor_id)) return false;
      has_anchor_id = true;
    } else if (key == "engine_flavor") {
      if (has_engine_flavor || !reader.ParseString(profile.engine_flavor)) {
        return false;
      }
      has_engine_flavor = true;
    } else if (key == "created_at") {
      if (has_created_at || !reader.ParseString(profile.created_at)) {
        return false;
      }
      has_created_at = true;
    } else if (key == "deleted") {
      if (has_deleted || !reader.ParseBool(profile.deleted)) return false;
      has_deleted = true;
    } else {
      return false;
    }

    if (reader.ConsumeChar(',')) {
      continue;
    }
    if (reader.ConsumeChar('}')) {
      break;
    }
    return false;
  }

  return has_id && has_name && has_anchor_id && has_engine_flavor &&
         has_created_at && has_deleted;
}

bool ParseSnapshotJson(std::string_view content, ParsedSnapshot& out) {
  JsonReader reader(content);
  if (!reader.ConsumeChar('{')) {
    return false;
  }

  bool has_snapshot_id = false;
  bool has_profile_id = false;
  bool has_label = false;
  bool has_created_at = false;
  bool has_profile = false;
  bool has_sha256 = false;

  if (reader.PeekChar('}')) {
    return false;
  }

  while (true) {
    std::string key;
    if (!reader.ParseString(key) || !reader.ConsumeChar(':')) {
      return false;
    }

    if (key == "snapshot_id") {
      if (has_snapshot_id || !reader.ParseString(out.record.snapshot_id)) {
        return false;
      }
      has_snapshot_id = true;
    } else if (key == "profile_id") {
      if (has_profile_id || !reader.ParseString(out.record.profile_id)) {
        return false;
      }
      has_profile_id = true;
    } else if (key == "label") {
      if (has_label || !reader.ParseString(out.record.label)) {
        return false;
      }
      has_label = true;
    } else if (key == "created_at") {
      if (has_created_at || !reader.ParseString(out.record.created_at)) {
        return false;
      }
      has_created_at = true;
    } else if (key == "profile") {
      if (has_profile || !ParseProfileObject(reader, out.profile)) {
        return false;
      }
      has_profile = true;
    } else if (key == "sha256") {
      if (has_sha256 || !reader.ParseString(out.record.sha256)) {
        return false;
      }
      has_sha256 = true;
    } else {
      return false;
    }

    if (reader.ConsumeChar(',')) {
      continue;
    }
    if (reader.ConsumeChar('}')) {
      break;
    }
    return false;
  }

  reader.SkipWhitespace();
  if (!reader.AtEnd()) {
    return false;
  }

  return has_snapshot_id && has_profile_id && has_label && has_created_at &&
         has_profile && has_sha256;
}

bool ReadFileToString(const std::filesystem::path& root,
                      const std::filesystem::path& path, std::string& out) {
  if (!IsPathWithinRoot(root, path)) {
    return false;
  }
  std::error_code ec;
  if (std::filesystem::is_symlink(path, ec) || ec ||
      !std::filesystem::is_regular_file(path, ec) || ec) {
    return false;
  }
  std::ifstream in(path, std::ios::in | std::ios::binary);
  if (!in.is_open()) {
    return false;
  }
  std::ostringstream ss;
  ss << in.rdbuf();
  if (in.bad()) {
    return false;
  }
  out = ss.str();
  return true;
}

bool AtomicWriteFile(const std::filesystem::path& root,
                     const std::filesystem::path& target,
                     std::string_view content) {
  if (!IsPathWithinRoot(root, target)) {
    return false;
  }
  std::error_code sym_ec;
  if (std::filesystem::is_symlink(target, sym_ec)) {
    return false;
  }

  std::filesystem::path tmp = target;
  tmp += ".tmp";
  if (!IsPathWithinRoot(root, tmp) || std::filesystem::is_symlink(tmp, sym_ec)) {
    return false;
  }

  return prismd::platform::WriteFileDurable(tmp, target, content, true);
}

}  // namespace

SnapshotStore::SnapshotStore(std::filesystem::path data_dir)
    : data_dir_(std::move(data_dir)),
      snapshots_dir_(data_dir_ / "snapshots") {
  std::error_code ec;
  std::filesystem::create_directories(snapshots_dir_, ec);
}

std::optional<SnapshotRecord> SnapshotStore::CreateSnapshot(
    const ProfileRecord& profile, const std::string& label) {
  if (!IsSafeSnapshotId(profile.id)) {
    return std::nullopt;
  }

  std::lock_guard<std::mutex> lock(mu_);

  const auto profile_dir = ResolveProfileDir(snapshots_dir_, profile.id);
  if (!profile_dir.has_value()) {
    return std::nullopt;
  }

  std::error_code ec;
  std::filesystem::create_directories(*profile_dir, ec);
  if (ec || !IsPathWithinRoot(snapshots_dir_, *profile_dir) ||
      std::filesystem::is_symlink(*profile_dir, ec)) {
    return std::nullopt;
  }

  const std::string created_at = NowIsoUtc();
  const auto now_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                          std::chrono::system_clock::now().time_since_epoch())
                          .count();

  std::string snapshot_id;
  std::filesystem::path target_path;
  for (int attempt = 0; attempt < 8; ++attempt) {
    const uint64_t seq = next_seq_++;
    const std::string seed = profile.id + ":" + label + ":" + created_at + ":" +
                             std::to_string(now_ns) + ":" + std::to_string(seq);
    snapshot_id = "snap-" + Sha256Hex(seed).substr(0, 16);
    const auto resolved =
        ResolveSnapshotPath(snapshots_dir_, profile.id, snapshot_id);
    if (!resolved.has_value()) {
      return std::nullopt;
    }
    target_path = *resolved;
    std::error_code exists_ec;
    if (!std::filesystem::exists(target_path, exists_ec) && !exists_ec) {
      break;
    }
    if (attempt == 7) {
      return std::nullopt;
    }
  }

  const std::string canonical_payload = BuildCanonicalPayload(
      snapshot_id, profile.id, label, created_at, profile);
  const std::string checksum = Sha256Hex(canonical_payload);
  if (!IsLowerHex64(checksum)) {
    return std::nullopt;
  }

  SnapshotRecord record;
  record.snapshot_id = std::move(snapshot_id);
  record.profile_id = profile.id;
  record.label = label;
  record.created_at = created_at;
  record.sha256 = checksum;

  const std::string json_doc = BuildSnapshotJson(record, profile);
  if (!AtomicWriteFile(snapshots_dir_, target_path, json_doc)) {
    return std::nullopt;
  }

  return record;
}

std::vector<SnapshotRecord> SnapshotStore::ListSnapshots(
    const std::string& profile_id) const {
  std::vector<SnapshotRecord> out;
  if (!IsSafeSnapshotId(profile_id)) {
    return out;
  }

  std::lock_guard<std::mutex> lock(mu_);

  const auto profile_dir = ResolveProfileDir(snapshots_dir_, profile_id);
  if (!profile_dir.has_value()) {
    return out;
  }

  std::error_code ec;
  if (!std::filesystem::exists(*profile_dir, ec) || ec ||
      !std::filesystem::is_directory(*profile_dir, ec) || ec) {
    return out;
  }

  for (const auto& entry :
       std::filesystem::directory_iterator(*profile_dir, ec)) {
    if (ec) {
      break;
    }
    std::error_code status_ec;
    if (entry.is_symlink(status_ec) || status_ec ||
        !entry.is_regular_file(status_ec) || status_ec) {
      continue;
    }
    if (entry.path().extension() != ".json") {
      continue;
    }

    const std::string expected_id = entry.path().stem().string();
    if (!IsSafeSnapshotId(expected_id)) {
      continue;
    }

    std::string content;
    if (!ReadFileToString(snapshots_dir_, entry.path(), content)) {
      continue;
    }

    ParsedSnapshot parsed;
    if (!ParseSnapshotJson(content, parsed)) {
      continue;
    }

    if (parsed.record.profile_id != profile_id ||
        parsed.record.snapshot_id != expected_id) {
      continue;
    }

    out.push_back(std::move(parsed.record));
  }

  std::sort(out.begin(), out.end(),
            [](const SnapshotRecord& a, const SnapshotRecord& b) {
              if (a.created_at != b.created_at) {
                return a.created_at < b.created_at;
              }
              return a.snapshot_id < b.snapshot_id;
            });

  return out;
}

bool SnapshotStore::VerifySnapshot(const std::string& profile_id,
                                   const std::string& snapshot_id) const {
  if (!IsSafeSnapshotId(profile_id) || !IsSafeSnapshotId(snapshot_id)) {
    return false;
  }

  std::lock_guard<std::mutex> lock(mu_);

  const auto target_path =
      ResolveSnapshotPath(snapshots_dir_, profile_id, snapshot_id);
  if (!target_path.has_value()) {
    return false;
  }

  std::error_code ec;
  if (!std::filesystem::is_regular_file(*target_path, ec) || ec) {
    return false;
  }

  std::string content;
  if (!ReadFileToString(snapshots_dir_, *target_path, content)) {
    return false;
  }

  ParsedSnapshot parsed;
  if (!ParseSnapshotJson(content, parsed)) {
    return false;
  }

  if (parsed.record.profile_id != profile_id ||
      parsed.record.snapshot_id != snapshot_id ||
      parsed.profile.id != profile_id ||
      !IsLowerHex64(parsed.record.sha256)) {
    return false;
  }

  const std::string recomputed_payload = BuildCanonicalPayload(
      parsed.record.snapshot_id, parsed.record.profile_id, parsed.record.label,
      parsed.record.created_at, parsed.profile);
  const std::string recomputed_sha256 = Sha256Hex(recomputed_payload);
  return recomputed_sha256 == parsed.record.sha256;
}

}  // namespace prismd
