// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0

#include "policy_engine.h"

namespace prismd {

PolicyCheckResult EvaluateLaunchPolicy(const ProfileRecord& profile,
                                       const ProfileStore& store,
                                       const ProxyRelayManager& relays) {
  PolicyCheckResult result;

  for (const auto& eng : store.ListEngines()) {
    if (eng.engine == profile.engine_flavor &&
        store.VerifyEngineIntegrity(eng.engine, eng.version)) {
      result.verified_engine_present = true;
      break;
    }
  }

  if (!result.verified_engine_present) {
    result.blockers.push_back(
        "No SHA-256 verified custom Prism engine installed for flavor '" +
        profile.engine_flavor + "'");
  }

  if (relays.GetRelay(profile.id).has_value()) {
    result.proxy_relay_active = true;
  } else {
    result.warnings.push_back("No per-profile loopback proxy relay active");
  }

  result.launch_allowed = result.blockers.empty();
  return result;
}

}  // namespace prismd
