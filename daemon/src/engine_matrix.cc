// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Engine-to-Profile Coverage Matrix Aggregator

#include "engine_matrix.h"

#include <cstdio>
#include <map>
#include <sstream>
#include <string_view>
#include <utility>

namespace prismd {

namespace {

std::string JsonEscape(std::string_view s) {
  std::string out;
  out.reserve(s.size() + 8);
  for (char c : s) {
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
      default: {
        const unsigned char uc = static_cast<unsigned char>(c);
        if (uc < 0x20U) {
          char buf[7];
          std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned int>(uc));
          out += buf;
        } else {
          out.push_back(c);
        }
        break;
      }
    }
  }
  return out;
}

}  // namespace

EngineProfileMatrix BuildEngineProfileMatrix(const ProfileStore& store) {
  EngineProfileMatrix matrix{};

  std::map<std::string, EngineFlavorRow> rows_by_flavor;
  rows_by_flavor["chromium"].engine_flavor = "chromium";
  rows_by_flavor["gecko"].engine_flavor = "gecko";

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  for (const auto& profile : profiles) {
    if (profile.deleted) {
      continue;
    }
    ++matrix.total_active_profiles;
    auto& row = rows_by_flavor[profile.engine_flavor];
    row.engine_flavor = profile.engine_flavor;
    ++row.profile_count;
  }

  const std::vector<RegisteredEngine> engines = store.ListEngines();
  matrix.total_registered_engines = engines.size();
  for (const auto& e : engines) {
    auto& row = rows_by_flavor[e.engine];
    row.engine_flavor = e.engine;
    ++row.registered_binaries;
    if (!row.has_valid_binary && store.VerifyEngineIntegrity(e.engine, e.version)) {
      row.has_valid_binary = true;
    }
  }

  matrix.flavors.reserve(rows_by_flavor.size());
  for (auto& [flavor, row] : rows_by_flavor) {
    (void)flavor;
    matrix.flavors.push_back(std::move(row));
  }

  return matrix;
}

std::string EngineProfileMatrixToJson(const EngineProfileMatrix& matrix) {
  std::ostringstream out;
  out << "{\"total_active_profiles\":" << matrix.total_active_profiles
      << ",\"total_registered_engines\":" << matrix.total_registered_engines
      << ",\"flavors\":[";

  for (std::size_t i = 0; i < matrix.flavors.size(); ++i) {
    if (i > 0) {
      out << ',';
    }
    const auto& row = matrix.flavors[i];
    out << "{\"engine_flavor\":\"" << JsonEscape(row.engine_flavor)
        << "\",\"profile_count\":" << row.profile_count
        << ",\"registered_binaries\":" << row.registered_binaries
        << ",\"has_valid_binary\":" << (row.has_valid_binary ? "true" : "false")
        << '}';
  }

  out << "]}";
  return out.str();
}

}  // namespace prismd
