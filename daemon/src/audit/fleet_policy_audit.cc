// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Fleet Policy Audit Aggregator

#include "fleet_policy_audit.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <iomanip>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

namespace prismd {

namespace {

constexpr std::size_t kMaxJsonReserveBytes = 1024U * 1024U;

bool IsControlByte(char ch) {
  const unsigned char uch = static_cast<unsigned char>(ch);
  return uch < 0x20U || uch == 0x7FU;
}

bool HasControlByte(std::string_view value) {
  for (const char ch : value) {
    if (IsControlByte(ch)) {
      return true;
    }
  }
  return false;
}

std::string StripControlBytes(std::string_view value) {
  std::string clean;
  clean.reserve(value.size());
  for (const char ch : value) {
    if (!IsControlByte(ch)) {
      clean.push_back(ch);
    }
  }
  return clean;
}

std::size_t ComputeSafeReserve(std::size_t base,
                               std::size_t count,
                               std::size_t per_item) {
  std::size_t total = std::min(base, kMaxJsonReserveBytes);
  if (per_item > 0U && total < kMaxJsonReserveBytes) {
    const std::size_t rem = kMaxJsonReserveBytes - total;
    total += (count > rem / per_item) ? rem : (count * per_item);
  }
  return total;
}

void AppendJsonEscaped(std::string& out, std::string_view value) {
  out.push_back('"');
  for (const char ch : value) {
    const unsigned char uch = static_cast<unsigned char>(ch);
    switch (ch) {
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
        if (uch < 0x20U || uch == 0x7FU) {
          char buf[7];
          std::snprintf(buf, sizeof(buf), "\\u%04x",
                        static_cast<unsigned int>(uch));
          out.append(buf);
        } else {
          out.push_back(ch);
        }
        break;
    }
  }
  out.push_back('"');
}

void AppendJsonDouble(std::string& out, double value) {
  double safe_value = std::isfinite(value) ? value : 0.0;
  if (std::fabs(safe_value) < 0.005) {
    safe_value = 0.0;
  }
  std::ostringstream oss;
  oss.imbue(std::locale::classic());
  oss << std::fixed << std::setprecision(2) << safe_value;
  out.append(oss.str());
}

double ComputePercentage(std::size_t count, std::size_t total) {
  if (total == 0U) {
    return 0.0;
  }
  const double pct =
      (static_cast<double>(count) * 100.0) / static_cast<double>(total);
  return std::isfinite(pct) ? pct : 0.0;
}

bool IsBlank(std::string_view value) {
  for (const char ch : value) {
    if (std::isspace(static_cast<unsigned char>(ch)) == 0) {
      return false;
    }
  }
  return true;
}

bool IsValidEngineFlavor(std::string_view engine_flavor) {
  return engine_flavor == "chromium" || engine_flavor == "gecko";
}

void AppendStringsArray(std::string& out,
                        const std::vector<std::string>& items) {
  out.push_back('[');
  for (std::size_t i = 0; i < items.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    AppendJsonEscaped(out, items[i]);
  }
  out.push_back(']');
}

void AppendProfilesArray(std::string& out,
                         const std::vector<ProfilePolicyAuditEntry>& profiles) {
  out.push_back('[');
  for (std::size_t i = 0; i < profiles.size(); ++i) {
    if (i > 0) {
      out.push_back(',');
    }
    const ProfilePolicyAuditEntry& entry = profiles[i];
    out.append("{\"profile_id\":");
    AppendJsonEscaped(out, entry.profile_id);
    out.append(",\"name\":");
    AppendJsonEscaped(out, entry.name);
    out.append(",\"compliant\":");
    out.append(entry.compliant ? "true" : "false");
    out.append(",\"finding_count\":");
    out.append(std::to_string(entry.finding_count));
    out.append(",\"findings\":");
    AppendStringsArray(out, entry.findings);
    out.push_back('}');
  }
  out.push_back(']');
}

}  // namespace

FleetPolicyAudit BuildFleetPolicyAudit(
    const ProfileStore& store,
    const std::vector<AnchorSummary>& anchors) {
  FleetPolicyAudit audit{};

  const std::vector<ProfileRecord> profiles = store.ListProfiles();
  if (profiles.empty()) {
    return audit;
  }

  std::unordered_set<std::string_view> valid_anchors;
  valid_anchors.reserve(anchors.size());
  for (const AnchorSummary& anchor : anchors) {
    if (!anchor.anchor_id.empty() && !HasControlByte(anchor.anchor_id)) {
      valid_anchors.insert(anchor.anchor_id);
    }
  }

  audit.profiles.reserve(profiles.size());

  for (const ProfileRecord& p : profiles) {
    if (p.deleted) {
      continue;
    }

    ProfilePolicyAuditEntry entry{};
    entry.profile_id = StripControlBytes(p.id);
    entry.name = StripControlBytes(p.name);

    if (p.id.empty()) {
      entry.findings.push_back("Profile ID is empty");
    } else if (HasControlByte(p.id)) {
      entry.findings.push_back("Profile ID contains control characters");
    }

    if (HasControlByte(p.name)) {
      entry.findings.push_back("Profile name contains control characters");
    }
    if (IsBlank(entry.name)) {
      entry.findings.push_back("Profile name is empty");
    }

    if (!IsValidEngineFlavor(p.engine_flavor)) {
      entry.findings.push_back(
          "Unsupported engine flavor '" + StripControlBytes(p.engine_flavor) +
          "' (expected 'chromium' or 'gecko')");
    }

    if (p.anchor_id.empty()) {
      entry.findings.push_back("Hardware anchor is empty");
    } else if (HasControlByte(p.anchor_id)) {
      entry.findings.push_back("Hardware anchor contains control characters");
    } else if (valid_anchors.find(p.anchor_id) == valid_anchors.end()) {
      entry.findings.push_back("Unknown hardware anchor '" + p.anchor_id + "'");
    }

    entry.finding_count = entry.findings.size();
    entry.compliant = entry.findings.empty();

    ++audit.total_profiles;
    if (entry.compliant) {
      ++audit.compliant_profiles;
    } else {
      ++audit.non_compliant_profiles;
    }
    audit.total_findings += entry.finding_count;
    audit.profiles.push_back(std::move(entry));
  }

  audit.compliance_pct =
      ComputePercentage(audit.compliant_profiles, audit.total_profiles);

  return audit;
}

std::string FleetPolicyAuditToJson(const FleetPolicyAudit& audit) {
  std::string out;
  out.reserve(ComputeSafeReserve(256U, audit.profiles.size(), 128U));

  out.append("{\"total_profiles\":");
  out.append(std::to_string(audit.total_profiles));
  out.append(",\"compliant_profiles\":");
  out.append(std::to_string(audit.compliant_profiles));
  out.append(",\"non_compliant_profiles\":");
  out.append(std::to_string(audit.non_compliant_profiles));
  out.append(",\"compliance_pct\":");
  AppendJsonDouble(out, audit.compliance_pct);
  out.append(",\"total_findings\":");
  out.append(std::to_string(audit.total_findings));
  out.append(",\"profiles\":");
  AppendProfilesArray(out, audit.profiles);
  out.push_back('}');

  return out;
}

}  // namespace prismd
