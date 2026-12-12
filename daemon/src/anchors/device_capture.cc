// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0

#include "device_capture.h"
#include "crypto_vault.h"
#include "prism_cabi.h"

#include "platform_compat.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <vector>

namespace prismd {

namespace {

constexpr std::size_t kMaxCaptureJsonNestingDepth = 64;

bool IsSafeId(const std::string& id) {
  if (id.empty() || id.size() > kMaxCaptureIdBytes || id == ".") return false;
  for (char raw_c : id) {
    const unsigned char c = static_cast<unsigned char>(raw_c);
    if (!std::isalnum(c) && c != '-' && c != '_' && c != '.') return false;
  }
  return id.find("..") == std::string::npos;
}

bool HasControlBytes(const std::string& s) {
  for (char c : s) {
    const auto uc = static_cast<unsigned char>(c);
    if (uc < 0x20 || uc == 0x7f) return true;
  }
  return false;
}

bool IsJsonWhitespace(char c) {
  return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

bool IsHexDigit(char c) {
  return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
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

bool ValidateCaptureJson(const std::string& json, std::string& error_out) {
  if (json.empty()) {
    error_out = "Capture JSON payload is empty";
    return false;
  }
  if (json.size() > kMaxCaptureJsonBytes) {
    error_out = "Capture JSON payload exceeds maximum size";
    return false;
  }

  std::size_t start = 0;
  while (start < json.size() && IsJsonWhitespace(json[start])) {
    ++start;
  }
  if (start == json.size()) {
    error_out = "Capture JSON payload is empty";
    return false;
  }
  std::size_t end = json.size() - 1;
  while (end > start && IsJsonWhitespace(json[end])) {
    --end;
  }
  if (json[start] != '{' || json[end] != '}') {
    error_out = "Malformed capture JSON: root must be a JSON object";
    return false;
  }

  bool in_string = false;
  bool root_closed = false;
  std::vector<char> stack;
  stack.reserve(16);

  for (std::size_t i = start; i <= end; ++i) {
    const char c = json[i];
    const auto uc = static_cast<unsigned char>(c);
    if (in_string) {
      if (c == '\\') {
        if (i + 1 > end) {
          error_out = "Malformed capture JSON: unterminated escape sequence";
          return false;
        }
        const char esc = json[++i];
        if (esc == '"' || esc == '\\' || esc == '/' || esc == 'b' || esc == 'f' ||
            esc == 'n' || esc == 'r' || esc == 't') {
          continue;
        }
        if (esc == 'u') {
          if (i + 4 > end || !IsHexDigit(json[i + 1]) || !IsHexDigit(json[i + 2]) ||
              !IsHexDigit(json[i + 3]) || !IsHexDigit(json[i + 4])) {
            error_out = "Malformed capture JSON: invalid unicode escape";
            return false;
          }
          i += 4;
          continue;
        }
        error_out = "Malformed capture JSON: invalid escape sequence";
        return false;
      }
      if (c == '"') {
        in_string = false;
      } else if (uc < 0x20 || uc == 0x7f) {
        error_out = "Malformed capture JSON: unescaped control byte in string";
        return false;
      }
      continue;
    }

    if (root_closed) {
      if (!IsJsonWhitespace(c)) {
        error_out = "Malformed capture JSON: trailing content after root object";
        return false;
      }
      continue;
    }

    if ((uc < 0x20 && !IsJsonWhitespace(c)) || uc == 0x7f) {
      error_out = "Malformed capture JSON: disallowed control byte";
      return false;
    }
    if (c == '"') {
      in_string = true;
    } else if (c == '{' || c == '[') {
      if (stack.size() >= kMaxCaptureJsonNestingDepth) {
        error_out = "Malformed capture JSON: nesting depth exceeded";
        return false;
      }
      stack.push_back(c);
    } else if (c == '}' || c == ']') {
      if (stack.empty()) {
        error_out = "Malformed capture JSON: unbalanced closing delimiter";
        return false;
      }
      const char expected = (c == '}') ? '{' : '[';
      if (stack.back() != expected) {
        error_out = "Malformed capture JSON: mismatched delimiters";
        return false;
      }
      stack.pop_back();
      if (stack.empty()) {
        root_closed = true;
      }
    }
  }

  if (in_string) {
    error_out = "Malformed capture JSON: unterminated string";
    return false;
  }
  if (!stack.empty() || !root_closed) {
    error_out = "Malformed capture JSON: unbalanced delimiters";
    return false;
  }
  return true;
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

bool AtomicWriteString(const std::filesystem::path& target,
                       const std::filesystem::path& base_dir,
                       const std::string& content) {
  if (!IsPathWithinDir(target, base_dir)) return false;
  auto tmp = target;
  tmp += ".tmp";
  if (!IsPathWithinDir(tmp, base_dir)) return false;
  return prismd::platform::WriteFileDurable(tmp, target, content, false);
}

std::string ExtractFlatField(const std::string& body, const std::string& key) {
  const std::string pat = "\"" + key + "\"";
  std::size_t search_from = 0;
  while (search_from < body.size()) {
    const auto pos = body.find(pat, search_from);
    if (pos == std::string::npos) return "";
    std::size_t p = pos + pat.size();
    while (p < body.size() && IsJsonWhitespace(body[p])) ++p;
    if (p >= body.size() || body[p] != ':') {
      search_from = pos + pat.size();
      continue;
    }
    ++p;
    while (p < body.size() && IsJsonWhitespace(body[p])) ++p;
    if (p >= body.size() || body[p] != '"') return "";

    std::string val;
    for (std::size_t i = p + 1; i < body.size(); ++i) {
      if (body[i] == '\\' && i + 1 < body.size()) {
        const char esc = body[++i];
        switch (esc) {
          case '"':
            val.push_back('"');
            break;
          case '\\':
            val.push_back('\\');
            break;
          case '/':
            val.push_back('/');
            break;
          case 'b':
            val.push_back('\b');
            break;
          case 'f':
            val.push_back('\f');
            break;
          case 'n':
            val.push_back('\n');
            break;
          case 'r':
            val.push_back('\r');
            break;
          case 't':
            val.push_back('\t');
            break;
          default:
            val.push_back(esc);
            break;
        }
      } else if (body[i] == '"') {
        return val;
      } else {
        val.push_back(body[i]);
      }
    }
    return "";
  }
  return "";
}

}  // namespace

std::string DeviceCaptureRecordToJson(const DeviceCaptureRecord& record) {
  std::ostringstream out;
  out << "{\"capture_id\":\"" << EscapeJsonString(record.capture_id)
      << "\",\"os_family\":\"" << EscapeJsonString(record.os_family)
      << "\",\"gpu_renderer\":\"" << EscapeJsonString(record.gpu_renderer)
      << "\",\"user_agent\":\"" << EscapeJsonString(record.user_agent)
      << "\",\"timezone\":\"" << EscapeJsonString(record.timezone)
      << "\",\"locale\":\"" << EscapeJsonString(record.locale)
      << "\",\"sha256\":\"" << EscapeJsonString(record.sha256) << "\"}";
  return out.str();
}

DeviceCaptureStore::DeviceCaptureStore(std::filesystem::path data_dir)
    : captures_dir_(std::move(data_dir) / "captures") {
  std::error_code ec;
  std::filesystem::create_directories(captures_dir_, ec);
  std::lock_guard<std::mutex> lock(mu_);
  LoadLocked();
}

void DeviceCaptureStore::LoadLocked() {
  captures_.clear();
  std::error_code ec;
  for (const auto& entry : std::filesystem::directory_iterator(captures_dir_, ec)) {
    std::error_code status_ec;
    const auto sym_status = entry.symlink_status(status_ec);
    if (status_ec || std::filesystem::is_symlink(sym_status) ||
        !std::filesystem::is_regular_file(sym_status)) {
      continue;
    }
    if (entry.path().extension() != ".json") continue;
    if (!IsPathWithinDir(entry.path(), captures_dir_)) continue;

    std::error_code size_ec;
    const auto file_size = entry.file_size(size_ec);
    if (size_ec || file_size == 0 || file_size > kMaxCaptureJsonBytes) continue;

    std::ifstream f(entry.path(), std::ios::in | std::ios::binary);
    if (!f.is_open()) continue;
    std::ostringstream ss;
    ss << f.rdbuf();
    std::string raw = ss.str();

    std::string json_err;
    if (!ValidateCaptureJson(raw, json_err)) continue;

    DeviceCaptureRecord rec;
    rec.capture_id = ExtractFlatField(raw, "capture_id");
    rec.os_family = ExtractFlatField(raw, "os_family");
    rec.gpu_renderer = ExtractFlatField(raw, "gpu_renderer");
    rec.user_agent = ExtractFlatField(raw, "user_agent");
    rec.timezone = ExtractFlatField(raw, "timezone");
    rec.locale = ExtractFlatField(raw, "locale");
    rec.sha256 = Sha256Hex(raw);

    if (!IsSafeId(rec.capture_id)) continue;
    if (HasControlBytes(rec.os_family) || HasControlBytes(rec.gpu_renderer) ||
        HasControlBytes(rec.user_agent) || HasControlBytes(rec.timezone) ||
        HasControlBytes(rec.locale)) {
      continue;
    }
    if (rec.os_family.size() > kMaxCaptureOsFamilyBytes ||
        rec.gpu_renderer.size() > kMaxCaptureGpuRendererBytes ||
        rec.user_agent.size() > kMaxCaptureUserAgentBytes ||
        rec.timezone.size() > kMaxCaptureTimezoneBytes ||
        rec.locale.size() > kMaxCaptureLocaleBytes) {
      continue;
    }
    captures_.push_back(std::move(rec));
  }
  std::sort(captures_.begin(), captures_.end(),
            [](const DeviceCaptureRecord& a, const DeviceCaptureRecord& b) {
              return a.capture_id < b.capture_id;
            });
}

CaptureImportResult DeviceCaptureStore::ImportCapture(const std::string& capture_id,
                                                      const std::string& os_family,
                                                      const std::string& gpu_renderer,
                                                      const std::string& user_agent,
                                                      const std::string& timezone,
                                                      const std::string& locale,
                                                      const std::string& raw_json) {
  if (!IsSafeId(capture_id)) {
    return {false, "Invalid or unsafe capture_id", {}};
  }
  if (os_family.empty() || gpu_renderer.empty() || user_agent.empty()) {
    return {false, "Missing required fields: os_family, gpu_renderer, user_agent", {}};
  }
  if (HasControlBytes(os_family)) {
    return {false, "Field contains disallowed control bytes: os_family", {}};
  }
  if (HasControlBytes(gpu_renderer)) {
    return {false, "Field contains disallowed control bytes: gpu_renderer", {}};
  }
  if (HasControlBytes(user_agent)) {
    return {false, "Field contains disallowed control bytes: user_agent", {}};
  }
  if (HasControlBytes(timezone)) {
    return {false, "Field contains disallowed control bytes: timezone", {}};
  }
  if (HasControlBytes(locale)) {
    return {false, "Field contains disallowed control bytes: locale", {}};
  }
  if (os_family.size() > kMaxCaptureOsFamilyBytes) {
    return {false, "Field exceeds maximum length: os_family", {}};
  }
  if (gpu_renderer.size() > kMaxCaptureGpuRendererBytes) {
    return {false, "Field exceeds maximum length: gpu_renderer", {}};
  }
  if (user_agent.size() > kMaxCaptureUserAgentBytes) {
    return {false, "Field exceeds maximum length: user_agent", {}};
  }
  if (timezone.size() > kMaxCaptureTimezoneBytes) {
    return {false, "Field exceeds maximum length: timezone", {}};
  }
  if (locale.size() > kMaxCaptureLocaleBytes) {
    return {false, "Field exceeds maximum length: locale", {}};
  }

  std::string json_error;
  if (!ValidateCaptureJson(raw_json, json_error)) {
    return {false, json_error, {}};
  }

  // Cross-Realm Coherence Gate via native C++20 engine C-ABI!
  if (prism_webgl_validate_pair(os_family.c_str(), gpu_renderer.c_str()) != 1) {
    return {false,
            "Cross-realm hardware contradiction rejected: os_family='" + os_family +
                "' is incompatible with gpu_renderer='" + gpu_renderer + "'",
            {}};
  }

  DeviceCaptureRecord rec;
  rec.capture_id = capture_id;
  rec.os_family = os_family;
  rec.gpu_renderer = gpu_renderer;
  rec.user_agent = user_agent;
  rec.timezone = timezone.empty() ? "UTC" : timezone;
  rec.locale = locale.empty() ? "en-US" : locale;
  rec.sha256 = Sha256Hex(raw_json);

  std::lock_guard<std::mutex> lock(mu_);
  auto dest = captures_dir_ / (capture_id + ".json");
  if (!AtomicWriteString(dest, captures_dir_, raw_json)) {
    return {false, "Failed to persist capture atomically", {}};
  }

  captures_.erase(
      std::remove_if(captures_.begin(), captures_.end(),
                     [&](const DeviceCaptureRecord& r) { return r.capture_id == capture_id; }),
      captures_.end());
  captures_.push_back(rec);
  return {true, "", rec};
}

std::vector<DeviceCaptureRecord> DeviceCaptureStore::ListCaptures() const {
  std::lock_guard<std::mutex> lock(mu_);
  return captures_;
}

}  // namespace prismd
