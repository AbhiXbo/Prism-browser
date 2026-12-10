// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Native C++20 Per-Profile WebRTC Leak Protection Auditor

#pragma once

#include <cstddef>
#include <string>

#include "profile_store.h"
#include "proxy_relay.h"

namespace prismd {

struct WebRtcLeakAudit {
  bool private_lan_ip_blocked = true;
  bool mdns_local_host_stripped = true;
  bool ephemeral_ice_ufrag_enforced = true;
  std::size_t total_profiles = 0;
  std::size_t proxy_protected_profiles = 0;
  std::size_t active_relays = 0;
  double leak_protection_pct = 100.0;
};

WebRtcLeakAudit BuildWebRtcLeakAudit(const ProfileStore& store,
                                     const ProxyRelayManager& relays);

std::string WebRtcLeakAuditToJson(const WebRtcLeakAudit& audit);

}  // namespace prismd
