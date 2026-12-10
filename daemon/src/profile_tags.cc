// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0

#include "profile_tags.h"

#include <cerrno>
#include "platform_compat.h"

#include <fstream>
#include <sstream>
#include <string_view>
#include <system_error>
#include <utility>

namespace prismd {

namespace {

bool HasControlChar(std::string_view s) {
  for (char c : s) {
    const unsigned char uc = static_cast<unsigned char>(c);
    if (uc < 0x20U || uc == 0x7fU) {
      return true;
    }
  }
  return false;
}

std::string_view TrimAsciiSpaces(std::string_view s) {
  std::size_t start = 0;
  while (start < s.size() && s[start] == ' ') {
    ++start;
  }
  std::size_t end = s.size();
  while (end > start && s[end - 1] == ' ') {
    --end;
  }
  return s.substr(start, end - start);
}

std::string StripNulBytes(const std::string& s) {
  if (s.find('\0') == std::string::npos) {
    return s;
  }
  std::string out;
  out.reserve(s.size());
  for (char c : s) {
    if (c != '\0') {
      out.push_back(c);
    }
  }
  return out;
}

std::string SanitizeTagsCsv(const std::string& tags_csv) {
  std::string out;
  std::size_t pos = 0;
  while (pos <= tags_csv.size()) {
    const std::size_t comma = tags_csv.find(',', pos);
    const std::string_view token =
        (comma == std::string::npos)
            ? std::string_view(tags_csv).substr(pos)
            : std::string_view(tags_csv).substr(pos, comma - pos);

    if (!HasControlChar(token)) {
      const std::string_view trimmed = TrimAsciiSpaces(token);
      if (!trimmed.empty() && trimmed.size() <= ProfileMetaStore::kMaxTagBytes) {
        if (!out.empty()) {
          out.push_back(',');
        }
        out.append(trimmed.data(), trimmed.size());
      }
    }

    if (comma == std::string::npos) {
      break;
    }
    pos = comma + 1;
  }
  return out;
}

std::string EscapeField(const std::string& s) {
  std::string out;
  out.reserve(s.size());
  for (char c : s) {
    switch (c) {
      case '\\':
        out.append("\\\\");
        break;
      case '\t':
        out.append("\\t");
        break;
      case '\n':
        out.append("\\n");
        break;
      case '\r':
        out.append("\\r");
        break;
      case '\0':
        break;
      default:
        out.push_back(c);
        break;
    }
  }
  return out;
}

std::string UnescapeField(const std::string& s) {
  std::string out;
  out.reserve(s.size());
  for (std::size_t i = 0; i < s.size(); ++i) {
    if (s[i] == '\\' && i + 1 < s.size()) {
      ++i;
      switch (s[i]) {
        case '\\':
          out.push_back('\\');
          break;
        case 't':
          out.push_back('\t');
          break;
        case 'n':
          out.push_back('\n');
          break;
        case 'r':
          out.push_back('\r');
          break;
        default:
          out.push_back('\\');
          out.push_back(s[i]);
          break;
      }
    } else if (s[i] != '\0') {
      out.push_back(s[i]);
    }
  }
  return out;
}

bool AtomicWriteFile(const std::filesystem::path& target,
                     const std::string& content) {
  std::filesystem::path tmp = target;
  tmp += ".tmp";

  return prismd::platform::WriteFileDurable(tmp, target, content, true);
}

}  // namespace

bool ProfileMetaStore::IsValidProfileId(const std::string& profile_id) {
  if (profile_id.empty() || profile_id == ".") {
    return false;
  }
  if (profile_id.find("..") != std::string::npos) {
    return false;
  }
  bool has_non_space = false;
  for (char c : profile_id) {
    const unsigned char uc = static_cast<unsigned char>(c);
    if (c == '/' || c == '\\' || uc < 0x20U || uc == 0x7fU) {
      return false;
    }
    if (c != ' ') {
      has_non_space = true;
    }
  }
  return has_non_space;
}

bool ProfileMetaStore::IsValidTag(const std::string& tag) {
  if (HasControlChar(tag) || tag.find(',') != std::string::npos) {
    return false;
  }
  const std::string_view trimmed = TrimAsciiSpaces(tag);
  return !trimmed.empty() && trimmed.size() <= kMaxTagBytes;
}

ProfileMetaStore::ProfileMetaStore(std::filesystem::path data_dir)
    : data_dir_(std::move(data_dir)),
      db_file_(data_dir_ / "profile_meta.db") {
  std::error_code ec;
  if (!data_dir_.empty()) {
    std::filesystem::create_directories(data_dir_, ec);
  }
  std::lock_guard<std::mutex> lock(mu_);
  LoadLocked();
}

void ProfileMetaStore::LoadLocked() {
  meta_by_id_.clear();
  std::error_code ec;
  if (!std::filesystem::exists(db_file_, ec) || ec) {
    return;
  }

  std::ifstream in(db_file_);
  if (!in.is_open()) {
    return;
  }

  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') {
      line.pop_back();
    }
    if (line.empty()) {
      continue;
    }

    const std::size_t t1 = line.find('\t');
    if (t1 == std::string::npos) continue;
    const std::size_t t2 = line.find('\t', t1 + 1);
    if (t2 == std::string::npos) continue;
    const std::size_t t3 = line.find('\t', t2 + 1);
    if (t3 == std::string::npos) continue;

    ProfileMeta meta;
    meta.profile_id = UnescapeField(line.substr(0, t1));
    if (!IsValidProfileId(meta.profile_id)) {
      continue;
    }
    meta.group_name = UnescapeField(line.substr(t1 + 1, t2 - (t1 + 1)));
    meta.tags_csv = SanitizeTagsCsv(
        UnescapeField(line.substr(t2 + 1, t3 - (t2 + 1))));
    meta.notes = UnescapeField(line.substr(t3 + 1));
    meta_by_id_[meta.profile_id] = std::move(meta);
  }
}

void ProfileMetaStore::PersistLocked() const {
  if (db_file_.empty()) {
    return;
  }
  std::ostringstream oss;
  for (const auto& [id, meta] : meta_by_id_) {
    (void)id;
    if (!IsValidProfileId(meta.profile_id)) {
      continue;
    }
    oss << EscapeField(meta.profile_id) << '\t'
        << EscapeField(meta.group_name) << '\t'
        << EscapeField(meta.tags_csv) << '\t'
        << EscapeField(meta.notes) << '\n';
  }
  (void)AtomicWriteFile(db_file_, oss.str());
}

ProfileMeta ProfileMetaStore::SetMeta(const std::string& profile_id,
                                      const std::string& group_name,
                                      const std::string& tags_csv,
                                      const std::string& notes) {
  if (!IsValidProfileId(profile_id)) {
    return ProfileMeta{};
  }
  std::lock_guard<std::mutex> lock(mu_);
  ProfileMeta meta{profile_id, StripNulBytes(group_name),
                   SanitizeTagsCsv(tags_csv), StripNulBytes(notes)};
  meta_by_id_[profile_id] = meta;
  PersistLocked();
  return meta;
}

std::optional<ProfileMeta> ProfileMetaStore::GetMeta(
    const std::string& profile_id) const {
  if (!IsValidProfileId(profile_id)) {
    return std::nullopt;
  }
  std::lock_guard<std::mutex> lock(mu_);
  const auto it = meta_by_id_.find(profile_id);
  if (it == meta_by_id_.end()) {
    return std::nullopt;
  }
  return it->second;
}

}  // namespace prismd
