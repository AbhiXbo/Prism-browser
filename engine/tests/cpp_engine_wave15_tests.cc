// Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v18.0.0 (Wave 15) — C++20 Unit Tests (#33 WebAuthn FIDO2 & #34 Hardware Bus Guard)

#include <cassert>
#include <iostream>
#include <string>

#include "prism/hardware_bus/prism_nfc_serial_midi_guard.h"
#include "prism/webauthn_fido2/prism_webauthn_fido2_guard.h"

namespace {

void TestWebAuthnFido2() {
  using namespace prism::webauthn_fido2;

  WebAuthnFido2Guard guard(0x181818ULL);

  // AAGUID determinism, profile isolation, and RFC UUIDv4 version/variant masking.
  WebAuthnFido2Guard guard_dup(0x181818ULL);
  const auto aaguid_a1 = guard.DeriveProfileAaguid("prof-a");
  const auto aaguid_a2 = guard_dup.DeriveProfileAaguid("prof-a");
  const auto aaguid_b = guard.DeriveProfileAaguid("prof-b");
  assert(aaguid_a1 == aaguid_a2);
  assert(aaguid_a1 != aaguid_b);
  assert((aaguid_a1[6] & 0xF0U) == 0x40U);
  assert((aaguid_a1[8] & 0xC0U) == 0x80U);

  // Invalid scope / empty user handle boundaries must be denied.
  MakeCredentialRequest empty_prof{"", "bank.example", "user01", "hash01", true, true};
  assert(guard.MakeCredential(empty_prof).status == CtapStatus::kDeniedInvalidScope);
  MakeCredentialRequest bad_rp{"prof-a", "https://bank.example", "user01", "hash01", true, true};
  assert(guard.MakeCredential(bad_rp).status == CtapStatus::kDeniedInvalidScope);
  MakeCredentialRequest empty_user{"prof-a", "bank.example", "", "hash01", true, true};
  assert(guard.MakeCredential(empty_user).status == CtapStatus::kDeniedInvalidScope);

  // Missing user presence must be denied.
  MakeCredentialRequest no_up{"prof-a", "bank.example", "user01", "hash01", false, false};
  assert(guard.MakeCredential(no_up).status == CtapStatus::kDeniedUserPresenceRequired);

  // Required user verification without UV must be denied.
  MakeCredentialRequest no_uv{"prof-a", "bank.example", "user01", "hash01", true, false,
                              UserVerificationPolicy::kRequired, ResidentKeyPolicy::kRequired};
  assert(guard.MakeCredential(no_uv).status == CtapStatus::kDeniedUserVerificationRequired);

  // Valid registration succeeds with attestation="none" and sign_count=1.
  MakeCredentialRequest mk{"prof-a", "Bank.Example", "user01", "hash01", true, true,
                           UserVerificationPolicy::kRequired, ResidentKeyPolicy::kRequired};
  auto created = guard.MakeCredential(mk);
  assert(created.Ok());
  assert(created.attestation_format == "none");
  assert(created.sign_count == 1U);
  assert(created.aaguid == aaguid_a1);
  assert(guard.CountCredentialsForProfile("prof-a") == 1U);

  // Identical seed & request sequence must produce deterministic credential IDs and signatures.
  auto created_dup = guard_dup.MakeCredential(mk);
  assert(created_dup.Ok());
  assert(created_dup.credential_id_hex == created.credential_id_hex);

  // Cross-profile assertion MUST be denied.
  GetAssertionRequest cross_prof{"prof-b", "bank.example", created.credential_id_hex, "ch1", true, true};
  assert(guard.GetAssertion(cross_prof).status == CtapStatus::kDeniedCrossProfile);

  // Cross-RP assertion MUST be denied.
  GetAssertionRequest cross_rp{"prof-a", "phish.example", created.credential_id_hex, "ch1", true, true};
  assert(guard.GetAssertion(cross_rp).status == CtapStatus::kDeniedCrossRpId);

  // Unknown credential ID and missing UV/UP on GetAssertion must be denied.
  GetAssertionRequest unknown_cred{"prof-a", "bank.example", "deadbeef", "ch1", true, true};
  assert(guard.GetAssertion(unknown_cred).status == CtapStatus::kDeniedNotFound);
  GetAssertionRequest bad_scope_assert{"prof-a", "bad/rp", created.credential_id_hex, "ch1", true, true};
  assert(guard.GetAssertion(bad_scope_assert).status == CtapStatus::kDeniedInvalidScope);
  GetAssertionRequest assert_no_uv{"prof-a", "bank.example", created.credential_id_hex, "ch1", true,
                                   false, UserVerificationPolicy::kRequired};
  assert(guard.GetAssertion(assert_no_uv).status == CtapStatus::kDeniedUserVerificationRequired);

  // Valid assertion increments monotonic sign_count.
  GetAssertionRequest ok_req{"prof-a", "bank.example", created.credential_id_hex, "ch1", true, true,
                             UserVerificationPolicy::kRequired};
  auto a1 = guard.GetAssertion(ok_req);
  assert(a1.Ok());
  assert(a1.sign_count == 2U);
  assert((a1.flags & 0x05U) == 0x05U);

  auto a1_dup = guard_dup.GetAssertion(ok_req);
  assert(a1_dup.Ok());
  assert(a1_dup.signature_hex == a1.signature_hex);

  auto a2 = guard.GetAssertion(ok_req);
  assert(a2.Ok());
  assert(a2.sign_count == 3U);
  assert(a1.signature_hex != a2.signature_hex);

  // Empty credential_id_hex discovers resident key case-insensitively on RP ID.
  GetAssertionRequest resident_req{"prof-a", "BANK.EXAMPLE", "", "ch2", true, false,
                                   UserVerificationPolicy::kPreferred};
  auto a3 = guard.GetAssertion(resident_req);
  assert(a3.Ok());
  assert(a3.credential_id_hex == created.credential_id_hex);
  assert(a3.sign_count == 4U);
  assert(a3.flags == 0x01U);

  assert(guard.PurgeProfile("prof-unknown") == 0U);
  assert(guard.PurgeProfile("prof-a") == 1U);
  assert(guard.PurgeProfile("prof-a") == 0U);
  assert(guard.CountCredentialsForProfile("prof-a") == 0U);
}

void TestHardwareBusGuard() {
  using namespace prism::hardware_bus;

  HardwareBusIsolationGuard guard(BusPolicyMode::kBlockAll);

  // SurfaceToString returns expected labels for all surfaces.
  assert(std::string(HardwareBusIsolationGuard::SurfaceToString(BusSurface::kWebNfc)) == "WebNFC");
  assert(std::string(HardwareBusIsolationGuard::SurfaceToString(BusSurface::kWebSerial)) == "WebSerial");
  assert(std::string(HardwareBusIsolationGuard::SurfaceToString(BusSurface::kWebMidi)) == "WebMIDI");
  assert(std::string(HardwareBusIsolationGuard::SurfaceToString(BusSurface::kWebXr)) == "WebXR");

  // Default blocks WebSerial/WebMIDI/WebNFC/WebXR.
  auto d1 = guard.EvaluateRequest("prof-a", "https://app.example", BusSurface::kWebSerial, true, true);
  assert(!d1.allowed);
  assert(guard.EnumerateDevices("prof-a", "https://app.example", BusSurface::kWebMidi).empty());

  // Insecure context and empty scope must always be denied.
  auto d_insec = guard.EvaluateRequest("prof-a", "http://app.example", BusSurface::kWebSerial, true, false);
  assert(!d_insec.allowed && d_insec.reason == "denied_insecure_context");
  auto d_empty_prof = guard.EvaluateRequest("", "https://app.example", BusSurface::kWebSerial, true, true);
  assert(!d_empty_prof.allowed && d_empty_prof.reason == "denied_invalid_scope");
  auto d_empty_orig = guard.EvaluateRequest("prof-a", "", BusSurface::kWebSerial, true, true);
  assert(!d_empty_orig.allowed && d_empty_orig.reason == "denied_invalid_scope");

  // VirtualizeEmpty returns allowed + empty list (still blocked on insecure context).
  guard.SetSurfacePolicy(BusSurface::kWebXr, BusPolicyMode::kVirtualizeEmpty);
  assert(guard.GetSurfacePolicy(BusSurface::kWebXr) == BusPolicyMode::kVirtualizeEmpty);
  auto d2 = guard.EvaluateRequest("prof-a", "https://xr.example", BusSurface::kWebXr, false, true);
  assert(d2.allowed && d2.expose_virtual_empty);
  assert(guard.EnumerateDevices("prof-a", "https://xr.example", BusSurface::kWebXr).empty());
  assert(!guard.EvaluateRequest("prof-a", "http://xr.example", BusSurface::kWebXr, true, false).allowed);

  // AllowlistedOnly isolates by (profile, origin, surface) and requires user gesture.
  guard.SetSurfacePolicy(BusSurface::kWebMidi, BusPolicyMode::kAllowlistedOnly);
  guard.SetSurfacePolicy(BusSurface::kWebSerial, BusPolicyMode::kAllowlistedOnly);
  guard.AllowOriginForProfile("", "https://synth.example", BusSurface::kWebMidi);
  guard.AllowOriginForProfile("prof-a", "", BusSurface::kWebMidi);
  guard.AllowOriginForProfile("prof-a", "https://synth.example", BusSurface::kWebMidi);
  guard.AllowOriginForProfile("prof-a", "HTTPS://SYNTH.EXAMPLE", BusSurface::kWebMidi);

  assert(!guard.EvaluateRequest("prof-a", "https://synth.example", BusSurface::kWebMidi, false, true).allowed);
  assert(guard.EvaluateRequest("prof-a", "https://synth.example", BusSurface::kWebMidi, true, true).allowed);
  assert(guard.EvaluateRequest("prof-a", "HTTPS://SYNTH.EXAMPLE", BusSurface::kWebMidi, true, true).allowed);
  assert(!guard.EvaluateRequest("prof-b", "https://synth.example", BusSurface::kWebMidi, true, true).allowed);
  // Surface isolation: WebMIDI allowlist must not grant WebSerial access.
  assert(!guard.EvaluateRequest("prof-a", "https://synth.example", BusSurface::kWebSerial, true, true).allowed);

  // Deterministic enumeration for allowlisted origin.
  const auto devs1 = guard.EnumerateDevices("prof-a", "https://synth.example", BusSurface::kWebMidi);
  const auto devs2 = guard.EnumerateDevices("prof-a", "HTTPS://SYNTH.EXAMPLE", BusSurface::kWebMidi);
  assert(devs1.size() == 1U);
  assert(devs2.size() == 1U);
  assert(devs1[0].surface == BusSurface::kWebMidi);
  assert(devs1[0].opaque_id == devs2[0].opaque_id);
  assert(devs1[0].generic_label == devs2[0].generic_label);
  assert(guard.EnumerateDevices("prof-b", "https://synth.example", BusSurface::kWebMidi).empty());

  // RevokeProfile removes access for the revoked profile without affecting others.
  guard.AllowOriginForProfile("prof-b", "https://synth.example", BusSurface::kWebMidi);
  guard.RevokeProfile("prof-a");
  assert(!guard.EvaluateRequest("prof-a", "https://synth.example", BusSurface::kWebMidi, true, true).allowed);
  assert(guard.EnumerateDevices("prof-a", "https://synth.example", BusSurface::kWebMidi).empty());
  assert(guard.EvaluateRequest("prof-b", "https://synth.example", BusSurface::kWebMidi, true, true).allowed);
}

}  // namespace

int main() {
  TestWebAuthnFido2();
  TestHardwareBusGuard();
  std::cout << "Prism Wave 15 C++20 tests (#33 webauthn_fido2, #34 hardware_bus) PASSED.\n";
  return 0;
}
