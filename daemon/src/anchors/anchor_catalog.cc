// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0

#include "anchor_catalog.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <string_view>
#include <system_error>

namespace prismd {

namespace {

void SkipWhitespace(std::string_view text, std::size_t& pos) {
  while (pos < text.size() &&
         std::isspace(static_cast<unsigned char>(text[pos])) != 0) {
    ++pos;
  }
}

bool ParseJsonString(std::string_view text, std::size_t& pos, std::string& out) {
  if (pos >= text.size() || text[pos] != '"') return false;
  ++pos;
  out.clear();
  while (pos < text.size()) {
    char c = text[pos++];
    if (c == '"') return true;
    if (c == '\\') {
      if (pos >= text.size()) return false;
      char esc = text[pos++];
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
        default:
          out.push_back(esc);
          break;
      }
    } else {
      out.push_back(c);
    }
  }
  return false;
}

void SkipJsonValue(std::string_view text, std::size_t& pos) {
  SkipWhitespace(text, pos);
  if (pos >= text.size()) return;

  if (text[pos] == '"') {
    std::string ignored;
    ParseJsonString(text, pos, ignored);
    return;
  }

  if (text[pos] == '{' || text[pos] == '[') {
    int depth = 0;
    while (pos < text.size()) {
      char c = text[pos];
      if (c == '"') {
        std::string ignored;
        if (!ParseJsonString(text, pos, ignored)) return;
        continue;
      }
      if (c == '{' || c == '[') {
        ++depth;
      } else if (c == '}' || c == ']') {
        --depth;
        ++pos;
        if (depth <= 0) return;
        continue;
      }
      ++pos;
    }
    return;
  }

  while (pos < text.size() && text[pos] != ',' && text[pos] != '}' &&
         text[pos] != ']' &&
         std::isspace(static_cast<unsigned char>(text[pos])) == 0) {
    ++pos;
  }
}

AnchorSummary ParseAnchorJson(std::string_view raw) {
  AnchorSummary summary;
  std::string fallback_anchor_id;
  std::string fallback_webgl_renderer;

  std::size_t pos = 0;
  SkipWhitespace(raw, pos);
  if (pos >= raw.size() || raw[pos] != '{') return summary;
  ++pos;

  while (pos < raw.size()) {
    SkipWhitespace(raw, pos);
    if (pos >= raw.size() || raw[pos] == '}') break;

    std::string key;
    if (!ParseJsonString(raw, pos, key)) break;

    SkipWhitespace(raw, pos);
    if (pos >= raw.size() || raw[pos] != ':') break;
    ++pos;

    SkipWhitespace(raw, pos);
    if (pos >= raw.size()) break;

    if (raw[pos] == '"') {
      std::string val;
      if (!ParseJsonString(raw, pos, val)) break;
      if (key == "capture_id") {
        summary.anchor_id = std::move(val);
      } else if (key == "anchor_id") {
        fallback_anchor_id = std::move(val);
      } else if (key == "os_family") {
        summary.os_family = std::move(val);
      } else if (key == "gpu_renderer") {
        summary.gpu_renderer = std::move(val);
      } else if (key == "webgl_renderer") {
        fallback_webgl_renderer = std::move(val);
      } else if (key == "timezone") {
        summary.timezone = std::move(val);
      }
    } else {
      SkipJsonValue(raw, pos);
    }

    SkipWhitespace(raw, pos);
    if (pos < raw.size() && raw[pos] == ',') {
      ++pos;
    } else if (pos < raw.size() && raw[pos] == '}') {
      break;
    } else {
      break;
    }
  }

  if (summary.anchor_id.empty()) {
    summary.anchor_id = std::move(fallback_anchor_id);
  }
  if (summary.gpu_renderer.empty()) {
    summary.gpu_renderer = std::move(fallback_webgl_renderer);
  }
  return summary;
}

std::vector<AnchorSummary> BuiltinFallbackAnchors() {
  std::vector<AnchorSummary> fallbacks = {
      {
          "real-android15-pixel-adreno750-in",
          "android",
          "Adreno (TM) 750",
          "Asia/Kolkata",
      },
      {
          "real-linux-ubuntu24-mesa-intel-de",
          "linux",
          "ANGLE (Intel, Mesa Intel(R) UHD Graphics (ADL-S GT1), OpenGL 4.6 Mesa 24.2.0)",
          "Europe/Berlin",
      },
      {
          "real-macos15-apple-m3-pro-us",
          "macos",
          "ANGLE (Apple, ANGLE Metal Renderer: Apple M3 Pro, Unspecified Version)",
          "America/Los_Angeles",
      },
      {
          "real-windows11-rtx4070-us",
          "windows",
          "ANGLE (NVIDIA, NVIDIA GeForce RTX 4070 (0x00002786) Direct3D11 vs_5_0 ps_5_0, D3D11)",
          "America/New_York",
      },
  };
  return fallbacks;
}

}  // namespace

std::vector<AnchorSummary> LoadBuiltinAnchors(const std::filesystem::path& samples_dir) {
  std::vector<AnchorSummary> anchors;

  std::error_code ec;
  if (!samples_dir.empty() && std::filesystem::exists(samples_dir, ec) && !ec &&
      std::filesystem::is_directory(samples_dir, ec) && !ec) {
    for (const auto& entry : std::filesystem::directory_iterator(samples_dir, ec)) {
      if (ec) break;
      std::error_code file_ec;
      if (!entry.is_regular_file(file_ec) || file_ec) continue;
      if (entry.path().extension() != ".json") continue;

      std::ifstream file(entry.path());
      if (!file.is_open()) continue;
      std::ostringstream ss;
      ss << file.rdbuf();
      AnchorSummary summary = ParseAnchorJson(ss.str());
      if (!summary.anchor_id.empty()) {
        anchors.push_back(std::move(summary));
      }
    }
  }

  if (anchors.empty()) {
    anchors = BuiltinFallbackAnchors();
  }

  std::sort(anchors.begin(), anchors.end(),
            [](const AnchorSummary& lhs, const AnchorSummary& rhs) {
              return lhs.anchor_id < rhs.anchor_id;
            });

  return anchors;
}

}  // namespace prismd
