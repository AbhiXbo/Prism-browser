// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Deterministic Profile Bundle JSON Serializer & SHA-256 Digest

#include "profile_bundle.h"

#include <cstddef>
#include <cstdio>
#include <string>
#include <string_view>

#include "crypto_vault.h"

namespace prismd {

namespace {

bool IsJsonWhitespace(char c) {
  return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

int HexDigitValue(char c) {
  if (c >= '0' && c <= '9') {
    return c - '0';
  }
  if (c >= 'a' && c <= 'f') {
    return 10 + (c - 'a');
  }
  if (c >= 'A' && c <= 'F') {
    return 10 + (c - 'A');
  }
  return -1;
}

bool AppendBounded(std::string& out, std::string_view text, std::size_t max_bytes) {
  if (text.size() > max_bytes || out.size() > max_bytes - text.size()) {
    return false;
  }
  out.append(text);
  return true;
}

bool AppendJsonEscaped(std::string& out, std::string_view input, std::size_t max_bytes) {
  for (char raw_c : input) {
    const unsigned char c = static_cast<unsigned char>(raw_c);
    switch (c) {
      case '"':
        if (!AppendBounded(out, "\\\"", max_bytes)) return false;
        break;
      case '\\':
        if (!AppendBounded(out, "\\\\", max_bytes)) return false;
        break;
      case '\b':
        if (!AppendBounded(out, "\\b", max_bytes)) return false;
        break;
      case '\f':
        if (!AppendBounded(out, "\\f", max_bytes)) return false;
        break;
      case '\n':
        if (!AppendBounded(out, "\\n", max_bytes)) return false;
        break;
      case '\r':
        if (!AppendBounded(out, "\\r", max_bytes)) return false;
        break;
      case '\t':
        if (!AppendBounded(out, "\\t", max_bytes)) return false;
        break;
      default:
        if (c < 0x20) {
          char buf[7];
          const int written =
              std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned int>(c));
          if (written != 6 || !AppendBounded(out, std::string_view(buf, 6), max_bytes)) {
            return false;
          }
        } else {
          if (out.size() >= max_bytes) return false;
          out.push_back(static_cast<char>(c));
        }
        break;
    }
  }
  return true;
}

// Parses a JSON string token starting at `pos` (which must point to '"').
// On success, advances `pos` past the closing '"' and writes the decoded bytes
// into `decoded` (if non-null). Rejects unescaped control characters and
// malformed escapes.
bool ParseJsonString(std::string_view json, std::size_t& pos, std::string* decoded) {
  if (pos >= json.size() || json[pos] != '"') {
    return false;
  }
  ++pos;
  if (decoded != nullptr) {
    decoded->clear();
  }

  while (pos < json.size()) {
    const unsigned char uc = static_cast<unsigned char>(json[pos]);
    if (uc == '"') {
      ++pos;
      return true;
    }
    if (uc < 0x20 || uc == 0x7f) {
      return false;
    }
    if (uc != '\\') {
      if (decoded != nullptr) {
        decoded->push_back(static_cast<char>(uc));
      }
      ++pos;
      continue;
    }

    ++pos;
    if (pos >= json.size()) {
      return false;
    }
    const char esc = json[pos++];
    switch (esc) {
      case '"':
      case '\\':
      case '/':
        if (decoded != nullptr) decoded->push_back(esc);
        break;
      case 'b':
        if (decoded != nullptr) decoded->push_back('\b');
        break;
      case 'f':
        if (decoded != nullptr) decoded->push_back('\f');
        break;
      case 'n':
        if (decoded != nullptr) decoded->push_back('\n');
        break;
      case 'r':
        if (decoded != nullptr) decoded->push_back('\r');
        break;
      case 't':
        if (decoded != nullptr) decoded->push_back('\t');
        break;
      case 'u': {
        if (pos + 4 > json.size()) {
          return false;
        }
        unsigned int code = 0;
        for (int i = 0; i < 4; ++i) {
          const int hv = HexDigitValue(json[pos + static_cast<std::size_t>(i)]);
          if (hv < 0) {
            return false;
          }
          code = (code << 4U) | static_cast<unsigned int>(hv);
        }
        pos += 4;
        if (decoded != nullptr) {
          if (code <= 0x7fU) {
            decoded->push_back(static_cast<char>(code));
          } else if (code <= 0x7ffU) {
            decoded->push_back(static_cast<char>(0xc0U | (code >> 6U)));
            decoded->push_back(static_cast<char>(0x80U | (code & 0x3fU)));
          } else {
            decoded->push_back(static_cast<char>(0xe0U | (code >> 12U)));
            decoded->push_back(static_cast<char>(0x80U | ((code >> 6U) & 0x3fU)));
            decoded->push_back(static_cast<char>(0x80U | (code & 0x3fU)));
          }
        }
        break;
      }
      default:
        return false;
    }
  }
  return false;
}

void SkipWhitespace(std::string_view json, std::size_t& pos) {
  while (pos < json.size() && IsJsonWhitespace(json[pos])) {
    ++pos;
  }
}

bool SkipJsonValue(std::string_view json, std::size_t& pos) {
  SkipWhitespace(json, pos);
  if (pos >= json.size()) {
    return false;
  }
  const char c = json[pos];
  if (c == '"') {
    return ParseJsonString(json, pos, nullptr);
  }
  if (c == '{' || c == '[') {
    std::size_t depth = 0;
    while (pos < json.size()) {
      const char ch = json[pos];
      if (ch == '"') {
        if (!ParseJsonString(json, pos, nullptr)) {
          return false;
        }
        continue;
      }
      if (ch == '{' || ch == '[') {
        ++depth;
      } else if (ch == '}' || ch == ']') {
        if (depth == 0) {
          return false;
        }
        --depth;
        if (depth == 0) {
          ++pos;
          return true;
        }
      }
      ++pos;
    }
    return false;
  }
  // Primitive value (number, true, false, null).
  const std::size_t start = pos;
  while (pos < json.size() && !IsJsonWhitespace(json[pos]) &&
         json[pos] != ',' && json[pos] != '}' && json[pos] != ']') {
    ++pos;
  }
  return pos > start;
}

}  // namespace

bool IsValidBundleProfileId(std::string_view profile_id) {
  if (profile_id.empty() || profile_id.size() > kMaxBundleProfileIdBytes ||
      profile_id == ".") {
    return false;
  }
  if (profile_id.find("..") != std::string_view::npos) {
    return false;
  }
  for (char c : profile_id) {
    const auto uc = static_cast<unsigned char>(c);
    if (c == '/' || c == '\\' || uc < 0x20 || uc == 0x7f) {
      return false;
    }
  }
  return true;
}

bool IsValidBundlePayloadSize(std::string_view payload) {
  return !payload.empty() && payload.size() <= kMaxProfileBundlePayloadBytes;
}

ProfileBundleValidationResult ValidateProfileBundlePayload(
    std::string_view json_payload) {
  if (json_payload.empty()) {
    return ProfileBundleValidationResult{
        false, "profile bundle payload must not be empty"};
  }
  if (json_payload.size() > kMaxProfileBundlePayloadBytes) {
    return ProfileBundleValidationResult{
        false, "profile bundle payload exceeds 64 MiB limit"};
  }

  for (char c : json_payload) {
    const auto uc = static_cast<unsigned char>(c);
    if ((uc < 0x20 && !IsJsonWhitespace(c)) || uc == 0x7f) {
      return ProfileBundleValidationResult{
          false, "profile bundle payload contains forbidden control characters"};
    }
  }

  std::size_t pos = 0;
  SkipWhitespace(json_payload, pos);
  if (pos >= json_payload.size() || json_payload[pos] != '{') {
    return ProfileBundleValidationResult{
        false, "profile bundle payload must be a JSON object"};
  }

  std::size_t end = json_payload.size();
  while (end > pos && IsJsonWhitespace(json_payload[end - 1])) {
    --end;
  }
  if (end <= pos + 1 || json_payload[end - 1] != '}') {
    return ProfileBundleValidationResult{
        false, "profile bundle payload must be a JSON object"};
  }

  const std::string_view trimmed = json_payload.substr(pos, end - pos);
  std::size_t cur = 1;  // Skip opening '{'.
  bool found_id = false;

  while (cur < trimmed.size()) {
    SkipWhitespace(trimmed, cur);
    if (cur >= trimmed.size()) {
      return ProfileBundleValidationResult{false, "malformed profile bundle JSON"};
    }
    if (trimmed[cur] == '}') {
      break;
    }

    std::string key;
    if (!ParseJsonString(trimmed, cur, &key)) {
      return ProfileBundleValidationResult{false, "malformed key in profile bundle JSON"};
    }

    SkipWhitespace(trimmed, cur);
    if (cur >= trimmed.size() || trimmed[cur] != ':') {
      return ProfileBundleValidationResult{false, "malformed key-value separator in profile bundle JSON"};
    }
    ++cur;
    SkipWhitespace(trimmed, cur);

    if (key == "id") {
      std::string profile_id;
      if (!ParseJsonString(trimmed, cur, &profile_id)) {
        return ProfileBundleValidationResult{
            false, "profile bundle id must be a valid JSON string"};
      }
      if (!IsValidBundleProfileId(profile_id)) {
        return ProfileBundleValidationResult{
            false,
            "invalid profile id in bundle payload: empty, contains control "
            "characters, or path traversal"};
      }
      found_id = true;
    } else {
      if (!SkipJsonValue(trimmed, cur)) {
        return ProfileBundleValidationResult{
            false, "malformed value in profile bundle JSON"};
      }
    }

    SkipWhitespace(trimmed, cur);
    if (cur < trimmed.size() && trimmed[cur] == ',') {
      ++cur;
    } else if (cur < trimmed.size() && trimmed[cur] == '}') {
      break;
    } else {
      return ProfileBundleValidationResult{false, "malformed profile bundle JSON"};
    }
  }

  if (!found_id) {
    return ProfileBundleValidationResult{
        false, "profile bundle payload missing required id field"};
  }
  return ProfileBundleValidationResult{true, ""};
}

ProfileBundle BuildProfileBundle(const ProfileRecord& profile,
                                 const std::optional<ProfileMeta>& meta) {
  if (!IsValidBundleProfileId(profile.id)) {
    return ProfileBundle{
        "", "", false,
        "invalid profile id: empty, contains control characters, or path traversal"};
  }
  if (meta.has_value() && !meta->profile_id.empty() &&
      !IsValidBundleProfileId(meta->profile_id)) {
    return ProfileBundle{
        "", "", false,
        "invalid metadata profile id: contains control characters or path traversal"};
  }

  const std::string_view group_name =
      meta.has_value() ? std::string_view(meta->group_name) : "";
  const std::string_view tags_csv =
      meta.has_value() ? std::string_view(meta->tags_csv) : "";
  const std::string_view notes =
      meta.has_value() ? std::string_view(meta->notes) : "";

  std::size_t raw_total = 0;
  const std::string_view fields[] = {
      profile.id, profile.name, profile.anchor_id, profile.engine_flavor,
      profile.created_at, group_name, tags_csv, notes};
  for (std::string_view field : fields) {
    if (field.size() > kMaxProfileBundlePayloadBytes ||
        raw_total > kMaxProfileBundlePayloadBytes - field.size()) {
      return ProfileBundle{
          "", "", false, "profile bundle payload exceeds 64 MiB limit"};
    }
    raw_total += field.size();
  }

  std::string payload;
  const std::size_t reserve_hint =
      (raw_total <= kMaxProfileBundlePayloadBytes - 256)
          ? (raw_total + 256)
          : kMaxProfileBundlePayloadBytes;
  payload.reserve(reserve_hint);

  const bool built =
      AppendBounded(payload, "{\"id\":\"", kMaxProfileBundlePayloadBytes) &&
      AppendJsonEscaped(payload, profile.id, kMaxProfileBundlePayloadBytes) &&
      AppendBounded(payload, "\",\"name\":\"", kMaxProfileBundlePayloadBytes) &&
      AppendJsonEscaped(payload, profile.name, kMaxProfileBundlePayloadBytes) &&
      AppendBounded(payload, "\",\"anchor_id\":\"", kMaxProfileBundlePayloadBytes) &&
      AppendJsonEscaped(payload, profile.anchor_id, kMaxProfileBundlePayloadBytes) &&
      AppendBounded(payload, "\",\"engine_flavor\":\"", kMaxProfileBundlePayloadBytes) &&
      AppendJsonEscaped(payload, profile.engine_flavor, kMaxProfileBundlePayloadBytes) &&
      AppendBounded(payload, "\",\"created_at\":\"", kMaxProfileBundlePayloadBytes) &&
      AppendJsonEscaped(payload, profile.created_at, kMaxProfileBundlePayloadBytes) &&
      AppendBounded(payload, "\",\"group_name\":\"", kMaxProfileBundlePayloadBytes) &&
      AppendJsonEscaped(payload, group_name, kMaxProfileBundlePayloadBytes) &&
      AppendBounded(payload, "\",\"tags_csv\":\"", kMaxProfileBundlePayloadBytes) &&
      AppendJsonEscaped(payload, tags_csv, kMaxProfileBundlePayloadBytes) &&
      AppendBounded(payload, "\",\"notes\":\"", kMaxProfileBundlePayloadBytes) &&
      AppendJsonEscaped(payload, notes, kMaxProfileBundlePayloadBytes) &&
      AppendBounded(payload, "\"}", kMaxProfileBundlePayloadBytes);

  if (!built || !IsValidBundlePayloadSize(payload)) {
    return ProfileBundle{
        "", "", false, "profile bundle payload exceeds 64 MiB limit"};
  }

  ProfileBundle bundle;
  bundle.json_payload = std::move(payload);
  bundle.sha256 = Sha256Hex(bundle.json_payload);
  bundle.ok = true;
  return bundle;
}

}  // namespace prismd
