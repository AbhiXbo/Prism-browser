// Prism Browser v17.0.0 (Wave 14) — C++20 Unit Tests (#31 Cursor Biometrics & #32 Autofill Isolation)

#include <cassert>
#include <cmath>
#include <cstring>
#include <iostream>
#include <string>

#include "prism/autofill_vault/prism_autofill_isolation.h"
#include "prism/cursor_biometrics/prism_cursor_biometrics.h"

namespace {

void TestCursorBiometrics() {
  using namespace prism::cursor_biometrics;

  SessionRng rng1(0xC0FFEE17ULL, 1);
  SessionRng rng2(0xC0FFEE17ULL, 1);
  for (int i = 0; i < 10; ++i) {
    assert(rng1.NextU64() == rng2.NextU64());
  }

  CursorTrajectoryGenerator traj;
  const double d_short = traj.EstimateFittsDurationMs(50.0, 24.0);
  const double d_long = traj.EstimateFittsDurationMs(800.0, 24.0);
  assert(d_long > d_short);
  assert(std::abs(CursorTrajectoryGenerator::MinimumJerk(0.0) - 0.0) < 1e-9);
  assert(std::abs(CursorTrajectoryGenerator::MinimumJerk(1.0) - 1.0) < 1e-9);

  SessionRng r_path(424242ULL);
  const auto pts = traj.Generate({10.0, 20.0}, {610.0, 420.0}, r_path, 100.0, 32.0);
  assert(pts.size() >= 10U);
  assert(std::abs(pts.front().x - 10.0) < 1e-9);
  assert(std::abs(pts.back().x - 610.0) < 1e-9);
  assert(std::abs(pts.back().y - 420.0) < 1e-9);
  for (std::size_t i = 1; i < pts.size(); ++i) {
    assert(pts[i].timestamp_ms > pts[i - 1].timestamp_ms);
  }

  KeystrokeCadenceGenerator keys;
  assert(keys.DigraphMultiplier('t', 'h') < keys.DigraphMultiplier('d', 'e') + 0.5);
  SessionRng r_keys(99917ULL);
  const auto evs = keys.GenerateSequence("Hello Prism!", r_keys, 500.0);
  assert(evs.size() == 12U);
  for (std::size_t i = 0; i < evs.size(); ++i) {
    assert(evs[i].key_up_ms > evs[i].key_down_ms);
    if (i > 0) {
      assert(evs[i].key_down_ms > evs[i - 1].key_down_ms);
    }
  }
}

void TestAutofillIsolation() {
  using namespace prism::autofill_vault;

  AutofillIsolationVault vault;
  CredentialEntry entry;
  entry.record_id = "cred-alpha-1";
  entry.scope = {"profile-alpha", "HTTPS", "App.Example.COM", 443};
  entry.username = SecureString("alice_user");
  entry.email = SecureString("alice@example.com");
  entry.password = SecureString("S3cr3t!Pass#17");
  entry.otp = SecureString("482910");
  assert(vault.StoreCredential(std::move(entry), 1000));
  assert(vault.CountForProfile("profile-alpha") == 1U);

  // Cross-profile fill MUST be denied.
  FillRequest cross_prof;
  cross_prof.request_id = 1;
  cross_prof.target_scope = {"profile-beta", "https", "app.example.com", 443};
  cross_prof.field = {"password", "current-password", "password"};
  cross_prof.has_explicit_user_gesture = true;
  cross_prof.user_gesture_token = 77;
  auto r_cross = vault.RequestAutofill(cross_prof);
  assert(!r_cross.Allowed());
  assert(r_cross.status == FillStatus::kDeniedCrossProfile);

  // Cross-origin fill MUST be denied.
  FillRequest cross_orig = cross_prof;
  cross_orig.request_id = 2;
  cross_orig.target_scope = {"profile-alpha", "https", "evil.example.com", 443};
  auto r_orig = vault.RequestAutofill(cross_orig);
  assert(!r_orig.Allowed());
  assert(r_orig.status == FillStatus::kDeniedCrossOrigin);

  // Missing user gesture for password MUST be denied.
  FillRequest no_gesture = cross_prof;
  no_gesture.request_id = 3;
  no_gesture.target_scope = {"profile-alpha", "https", "app.example.com", 443};
  no_gesture.has_explicit_user_gesture = false;
  auto r_nogest = vault.RequestAutofill(no_gesture);
  assert(!r_nogest.Allowed());
  assert(r_nogest.status == FillStatus::kDeniedMissingUserGesture);

  // Valid same-profile, same-origin, explicit gesture password fill MUST succeed.
  FillRequest ok_req = no_gesture;
  ok_req.request_id = 4;
  ok_req.has_explicit_user_gesture = true;
  ok_req.user_gesture_token = 99;
  auto r_ok = vault.RequestAutofill(ok_req);
  assert(r_ok.Allowed());
  assert(ConstantTimeEquals(r_ok.value.View(), "S3cr3t!Pass#17"));

  // Audit log MUST NOT leak credential values.
  for (const auto& rec : vault.GetAuditLog()) {
    const std::string line = FormatAuditRecord(rec);
    assert(line.find("S3cr3t!Pass#17") == std::string::npos);
    assert(line.find("alice_user") == std::string::npos);
  }

  // Volatile secure wipe test.
  char buf[16] = "TopSecretToken!";
  SecureZeroMemory(buf, sizeof(buf));
  for (char c : buf) {
    assert(c == 0);
  }

  assert(vault.PurgeProfile("profile-alpha", 2000) == 1U);
  assert(vault.CountForProfile("profile-alpha") == 0U);
}

}  // namespace

int main() {
  TestCursorBiometrics();
  TestAutofillIsolation();
  std::cout << "Prism Wave 14 C++20 tests (#31 cursor_biometrics, #32 autofill_vault) PASSED.\n";
  return 0;
}
