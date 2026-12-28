// Host tests for the turret logic: g++ -std=c++17 -I tests/host tests/host/test_turret.cpp && ./a.out
// They exercise the sketch's own functions, compiled unchanged, against tests/host/Arduino.h.
#include <cstdio>
#include <cstdlib>
#include "Servo.h"
#include "../../Source Codes/Sky_Forge_Logic.ino"

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

// Round-trip echo time for a target d cm away, as the sketch converts it (29 us/cm each way).
static long echoFor(long cm) { return cm * 58 + 10; }

static void queue(std::initializer_list<long> cms) {
  echoes.clear();
  for (long cm : cms) echoes.push_back(cm < 0 ? 0 : echoFor(cm));
}

int main() {
  const long NONE = MAX_DISTANCE_CM + 1;

  // readDistanceOnce: microseconds -> cm, and "no echo" -> out of range
  queue({20}); CHECK(readDistanceOnce() == 20);
  queue({-1}); CHECK(readDistanceOnce() == NONE);

  // readDistanceAvg: averages the in-range echoes, ignores the rest
  queue({20, 24}); CHECK(readDistanceAvg(2) == 22);
  queue({20, -1}); CHECK(readDistanceAvg(2) == 20);
  queue({-1, 45}); CHECK(readDistanceAvg(2) == NONE);
  // An echo from past MAX_DISTANCE_CM (a wall behind the target) is left out of the average,
  // not folded in: 20 cm and 60 cm must not average to a phantom target at 40 cm (or at 30).
  queue({60}); CHECK(readDistanceOnce() == 60);
  queue({20, 60}); CHECK(readDistanceAvg(2) == 20);
  queue({MAX_DISTANCE_CM, MAX_DISTANCE_CM + 1}); CHECK(readDistanceAvg(2) == MAX_DISTANCE_CM);
  queue({MAX_DISTANCE_CM + 1, 90}); CHECK(readDistanceAvg(2) == NONE);

  // An echo back within 58 us reads as 0 cm. That is the HC-SR04 ringing (or the sensor touching
  // something), not a target, so it must never count, alone or averaged with a real reading.
  queue({0}); CHECK(readDistanceOnce() == 0);
  queue({0, 0}); CHECK(readDistanceAvg(2) == NONE);
  queue({0, 24}); CHECK(readDistanceAvg(2) == 24);
  CHECK(voteDistance(0, 0, NONE) == NONE);
  CHECK(voteDistance(0, 3, 4) == 3);                           // the two real readings still agree

  // voteDistance: two readings in range that agree make a target
  CHECK(voteDistance(28, 27, NONE) == 27);
  CHECK(voteDistance(NONE, 12, 14) == 13);
  CHECK(voteDistance(10, 12, 11) == 10);                      // the closest-agreeing pair wins
  // ... and two that disagree do not: a stray 5 cm echo plus a 28 cm target is not a 16 cm target
  CHECK(voteDistance(5, 28, NONE) == NONE);
  CHECK(voteDistance(5, 28, 40) == NONE);
  CHECK(voteDistance(NONE, NONE, 20) == NONE);
  CHECK(voteDistance(30, 30 - VOTE_AGREE_CM, NONE) == 30 - (VOTE_AGREE_CM + 1) / 2);
  CHECK(voteDistance(30, 30 - VOTE_AGREE_CM - 1, NONE) == NONE);

  // aimAngleFor keeps the launcher inside the servo's range at both ends of the sweep
  for (int a = SCAN_MIN_ANGLE; a <= SCAN_MAX_ANGLE; a += SCAN_STEP) {
    CHECK(aimAngleFor(a) >= 0 && aimAngleFor(a) <= 180);
    if (a + AIM_ANGLE_OFFSET >= 0 && a + AIM_ANGLE_OFFSET <= 180) CHECK(aimAngleFor(a) == a + AIM_ANGLE_OFFSET);
  }

  // One sweep step with nothing in front: no engagement, and SAMPLES_PER_READ echoes per reading
  setup();
  Serial.take();
  CHECK(servoAim.read() == aimAngleFor(SCAN_MIN_ANGLE));  // power-up aim matches the first scan angle
  pulses = 0;
  echoes.clear();
  loop();
  std::string out = Serial.take();
  CHECK(pulses == 3 * SAMPLES_PER_READ);
  CHECK(out.find("scan a=0 d=0") != std::string::npos);
  CHECK(out.find("ENGAGE") == std::string::npos);

  // A target at 20 cm in every reading: the step engages, re-checks and fires
  scanAngle = 45;
  echoes.clear();
  for (int i = 0; i < 4 * SAMPLES_PER_READ; i++) echoes.push_back(echoFor(20));
  loop();
  out = Serial.take();
  CHECK(out.find("scan a=45 d=20") != std::string::npos);
  CHECK(out.find("ENGAGE at angle 45 dist=20") != std::string::npos);
  CHECK(out.find("FIRE!") != std::string::npos);
  CHECK(servoAim.read() == 45 + AIM_ANGLE_OFFSET);

  CHECK(servoTrigger.read() == FIRE_REST_ANGLE);  // the trigger arm returns after the shot

  // A second target inside the cooldown is aimed at but not fired on ...
  auto engageWith = [](long cm) {
    echoes.clear();
    for (int i = 0; i < SAMPLES_PER_READ; i++) echoes.push_back(echoFor(cm));
    engageAtAngle(90, cm);
    return Serial.take();
  };
  // (engageAtAngle reads millis() only after the aim move and the confirm reading, which take a
  // few hundred ms of delay() here, so start the second engagement right after the shot)
  fakeMillis = lastShotTime;
  out = engageWith(15);
  CHECK(out.find("Cooldown, not firing yet.") != std::string::npos);
  CHECK(out.find("FIRE!") == std::string::npos);
  CHECK(servoAim.read() == 90 + AIM_ANGLE_OFFSET);
  // ... and fired on once the cooldown has passed
  fakeMillis = lastShotTime + COOLDOWN_MS + 1;
  out = engageWith(15);
  CHECK(out.find("FIRE!") != std::string::npos);

  // A target that has gone by the confirm reading is not fired on
  fakeMillis += 10 * COOLDOWN_MS;
  echoes.clear();
  engageAtAngle(30, 20);  // no echoes queued: the confirm sees nothing
  out = Serial.take();
  CHECK(out.find("Target moved / out of fire range.") != std::string::npos);
  CHECK(out.find("FIRE!") == std::string::npos);

  // The very first shot may come straight after power-up (millis() starts at 0, like lastShotTime)
  hasFired = false;
  lastShotTime = 0;
  fakeMillis = 100;
  out = engageWith(10);
  CHECK(out.find("FIRE!") != std::string::npos);

  // millis() wraps to 0 (after ~49.7 days on the Nano). The cooldown is an unsigned difference,
  // so it still holds across the wrap; "now > lastShotTime + COOLDOWN_MS" would overflow and
  // either fire straight away or never again.
  hasFired = true;
  lastShotTime = (unsigned long)-200;   // a shot 200 ms before the wrap
  fakeMillis = lastShotTime;
  out = engageWith(15);
  CHECK(out.find("Cooldown, not firing yet.") != std::string::npos);
  fakeMillis = lastShotTime + COOLDOWN_MS + 1;   // past the wrap, and past the cooldown
  CHECK(fakeMillis < lastShotTime);
  out = engageWith(15);
  CHECK(out.find("FIRE!") != std::string::npos);

  // The sweep turns round at both ends and visits each end once
  scanAngle = SCAN_MAX_ANGLE - SCAN_STEP;
  scanDir = +1;
  std::string angles;
  for (int i = 0; i < 4; i++) {
    echoes.clear();
    loop();
    Serial.take();
    angles += std::to_string(scanAngle) + " ";
  }
  CHECK(angles == "180 171 162 153 ");
  scanAngle = SCAN_MIN_ANGLE + SCAN_STEP;
  scanDir = -1;
  echoes.clear(); loop(); Serial.take();
  CHECK(scanAngle == SCAN_MIN_ANGLE && scanDir == +1);
  echoes.clear(); loop(); Serial.take();
  CHECK(scanAngle == SCAN_MIN_ANGLE + SCAN_STEP);

  if (failures) { std::printf("%d check(s) failed\n", failures); return 1; }
  std::printf("all turret checks passed\n");
  return 0;
}
