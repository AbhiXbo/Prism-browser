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

  // Missing user presence must be denied.
  MakeCredentialRequest no_up{"prof-a", "bank.example", "user01", "hash01", false, false};
  assert(guard.MakeCredential(no_up).status == CtapStatus::kDeniedUserPresenceRequired);

  // Valid registration succeeds with attestation="none" and sign_count=1.
  MakeCredentialRequest mk{"prof-a", "Bank.Example", "user01", "hash01", true, true,
                           UserVerificationPolicy::kRequired, ResidentKeyPolicy::kRequired};
  auto created = guard.MakeCredential(mk);
  assert(created.Ok());
  assert(created.attestation_format == "none");
  assert(created.sign_count == 1U);
  assert(guard.CountCredentialsForProfile("prof-a") == 1U);

  // Cross-profile assertion MUST be denied.
  GetAssertionRequest cross_prof{"prof-b", "bank.example", created.credential_id_hex, "ch1", true, true};
  assert(guard.GetAssertion(cross_prof).status == CtapStatus::kDeniedCrossProfile);

  // Cross-RP assertion MUST be denied.
  GetAssertionRequest cross_rp{"prof-a", "phish.example", created.credential_id_hex, "ch1", true, true};
  assert(guard.GetAssertion(cross_rp).status == CtapStatus::kDeniedCrossRpId);

  // Valid assertion increments monotonic sign_count.
  GetAssertionRequest ok_req{"prof-a", "bank.example", created.credential_id_hex, "ch1", true, true,
                             UserVerificationPolicy::kRequired};
  auto a1 = guard.GetAssertion(ok_req);
  assert(a1.Ok());
  assert(a1.sign_count == 2U);
  assert((a1.flags & 0x05U) == 0x05U);

  auto a2 = guard.GetAssertion(ok_req);
  assert(a2.Ok());
  assert(a2.sign_count == 3U);
  assert(a1.signature_hex != a2.signature_hex);

  assert(guard.PurgeProfile("prof-a") == 1U);
  assert(guard.CountCredentialsForProfile("prof-a") == 0U);
}

void TestHardwareBusGuard() {
  using namespace prism::hardware_bus;

  HardwareBusIsolationGuard guard(BusPolicyMode::kBlockAll);

  // Default blocks WebSerial/WebMIDI/WebNFC/WebXR.
  auto d1 = guard.EvaluateRequest("prof-a", "https://app.example", BusSurface::kWebSerial, true, true);
  assert(!d1.allowed);
  assert(guard.EnumerateDevices("prof-a", "https://app.example", BusSurface::kWebMidi).empty());

  // VirtualizeEmpty returns allowed + empty list.
  guard.SetSurfacePolicy(BusSurface::kWebXr, BusPolicyMode::kVirtualizeEmpty);
  auto d2 = guard.EvaluateRequest("prof-a", "https://xr.example", BusSurface::kWebXr, false, true);
  assert(d2.allowed && d2.expose_virtual_empty);

  // AllowlistedOnly isolates by (profile, origin, surface) and requires user gesture.
  guard.SetSurfacePolicy(BusSurface::kWebMidi, BusPolicyMode::kAllowlistedOnly);
  guard.AllowOriginForProfile("prof-a", "https://synth.example", BusSurface::kWebMidi);

  assert(!guard.EvaluateRequest("prof-a", "https://synth.example", BusSurface::kWebMidi, false, true).allowed);
  assert(guard.EvaluateRequest("prof-a", "https://synth.example", BusSurface::kWebMidi, true, true).allowed);
  assert(!guard.EvaluateRequest("prof-b", "https://synth.example", BusSurface::kWebMidi, true, true).allowed);
  assert(guard.EnumerateDevices("prof-a", "https://synth.example", BusSurface::kWebMidi).size() == 1U);
  assert(guard.EnumerateDevices("prof-b", "https://synth.example", BusSurface::kWebMidi).empty());
}

}  // namespace

int main() {
  TestWebAuthnFido2();
  TestHardwareBusGuard();
  std::cout << "Prism Wave 15 C++20 tests (#33 webauthn_fido2, #34 hardware_bus) PASSED.\n";
  return 0;
}
