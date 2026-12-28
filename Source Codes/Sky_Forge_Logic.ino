/*
 Auto Turret – 3 Servos + 1 Ultrasonic + LED + Buzzer
 - Radar servo    on D6: sweeps HC-SR04 0–180–0
 - Aim servo      on D5: points launcher toward target
 - Trigger servo  on D3: fires when target is close
 - HC-SR04 TRIG   -> D9
 - HC-SR04 ECHO   -> D10
 - LED            -> D12
 - Buzzer         -> D2
*/

#include <Servo.h>  



// ---------- Pins ----------
const int TRIG_PIN          = 9;
const int ECHO_PIN          = 10;
const int SERVO_RADAR_PIN   = 6;   
const int SERVO_AIM_PIN     = 5;  
const int SERVO_TRIGGER_PIN = 3;   
const int LED_PIN           = 12;  
const int BUZZER_PIN        = 2;   



// ---------- Sweep & Scan Settings ----------
const int SCAN_MIN_ANGLE    = 0;
const int SCAN_MAX_ANGLE    = 180;

const int SCAN_STEP         = 9;   // degrees per radar step
const int STEP_DELAY_MS     = 8;   
const int SAMPLES_PER_READ  = 2;   // echoes averaged into each of the vote's three readings, and the confirm
const int MAX_DISTANCE_CM   = 30;

// ---------- Detection distances ----------
const int DETECT_DISTANCE_CM = 30;  
const int FIRE_DISTANCE_CM   = 30;   
const int VOTE_AGREE_CM      = 5;    // two readings count as the same target within this
// Readings past MAX_DISTANCE_CM come back as "nothing there", so raising a detection or firing
// distance alone would silently change nothing: the turret still could not see past
// MAX_DISTANCE_CM. Refuse to compile instead.
static_assert(DETECT_DISTANCE_CM <= MAX_DISTANCE_CM, "raise MAX_DISTANCE_CM too: no reading goes past it");
static_assert(FIRE_DISTANCE_CM <= MAX_DISTANCE_CM, "raise MAX_DISTANCE_CM too: no reading goes past it");
// ---------- Aiming & Trigger ----------
const int AIM_ANGLE_OFFSET   = 0;    

// Trigger servo angles – TUNE FOR YOUR MECHANISM
const int FIRE_REST_ANGLE    = 80;   
const int FIRE_SHOOT_ANGLE   = 15;   
const int FIRE_HOLD_MS       = 300;  

const int COOLDOWN_MS        = 1500; 

// ---------- Servos ----------
Servo servoRadar;
Servo servoAim;
Servo servoTrigger;

unsigned long lastShotTime = 0;
bool hasFired = false;      // no cooldown before the first shot

// Sweep state (0–180–0)
int scanAngle = SCAN_MIN_ANGLE;
int scanDir   = +1; 



// ---------- Ultrasonic helpers ----------
long readDistanceOnce() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  long duration = pulseIn(ECHO_PIN, HIGH, 30000); 
  if (duration == 0) return MAX_DISTANCE_CM + 1;

  long cm = duration / 29 / 2;
  if (cm < 0) return MAX_DISTANCE_CM + 1;
  return cm;
}

long readDistanceAvg(int samples) {
  long sum = 0;
  int good = 0;

  for (int i = 0; i < samples; i++) {
    long d = readDistanceOnce();
    if (d > 0 && d <= MAX_DISTANCE_CM) {
      sum += d;
      good++;
    }
    delay(20);
  }

  if (good == 0) return MAX_DISTANCE_CM + 1;
  return sum / good;
}



// ---------- 2-of-3 vote ----------
// A target counts when two of the three readings are in range AND agree with each other;
// the result is their mean, or MAX_DISTANCE_CM + 1 for nothing. Without the agreement check,
// one stray echo (5 cm) and a real target (28 cm) averaged to a target at 16 cm that wasn't there.
bool inRange(long d) { return d > 0 && d <= DETECT_DISTANCE_CM; }

long voteDistance(long d1, long d2, long d3) {
  const long pairs[3][2] = { {d1, d2}, {d1, d3}, {d2, d3} };
  long best = MAX_DISTANCE_CM + 1;
  long bestGap = VOTE_AGREE_CM + 1;
  for (int i = 0; i < 3; i++) {
    long a = pairs[i][0], b = pairs[i][1];
    long gap = a > b ? a - b : b - a;
    if (inRange(a) && inRange(b) && gap <= VOTE_AGREE_CM && gap < bestGap) {
      best = (a + b) / 2;   // the closest-agreeing pair wins
      bestGap = gap;
    }
  }
  return best;
}



// ---------- Aim angle for a radar angle ----------
// The launcher points AIM_ANGLE_OFFSET degrees off the radar, kept inside the servo's 0-180.
// setup() used to write scanAngle + AIM_ANGLE_OFFSET unclamped, so a negative offset sent the
// aim servo a negative angle at power-up.
int aimAngleFor(int radarAngle) {
  return constrain(radarAngle + AIM_ANGLE_OFFSET, 0, 180);
}



// ---------- Smooth aim servo move ----------
void smoothMoveServo(Servo &s, int fromA, int toA, int stepDelay = 2) {
  fromA = constrain(fromA, 0, 180);
  toA   = constrain(toA,   0, 180);

  if (fromA < toA) {
    for (int a = fromA; a <= toA; a++) {
      s.write(a);
      delay(stepDelay);
    }
  } else {
    for (int a = fromA; a >= toA; a--) {
      s.write(a);
      delay(stepDelay);
    }
  }
}



// ---------- Engage sequence at given angle ----------
void engageAtAngle(int angleDeg, long distanceCm) {
  Serial.print("ENGAGE at angle ");
  Serial.print(angleDeg);
  Serial.print(" dist=");
  Serial.println(distanceCm);

  
  servoRadar.write(angleDeg);
  delay(80);

  
  int aimTarget = aimAngleFor(angleDeg);
  smoothMoveServo(servoAim, servoAim.read(), aimTarget, 2);

  
  long dConfirm = readDistanceAvg(SAMPLES_PER_READ);
  Serial.print("Confirm dist=");
  Serial.println(dConfirm);

  if (dConfirm <= FIRE_DISTANCE_CM) {
    unsigned long now = millis();
    // Without hasFired, a target in the first 1.5 s after power-up was refused as
    // "Cooldown", since lastShotTime starts at 0 and so does millis().
    if (!hasFired || now - lastShotTime > COOLDOWN_MS) {
      Serial.println("FIRE!");

      
      digitalWrite(LED_PIN, HIGH);
      digitalWrite(BUZZER_PIN, HIGH);

      
      servoTrigger.write(FIRE_SHOOT_ANGLE);
      delay(FIRE_HOLD_MS);
      servoTrigger.write(FIRE_REST_ANGLE);

      
      digitalWrite(LED_PIN, LOW);
      digitalWrite(BUZZER_PIN, LOW);

      lastShotTime = now;
      hasFired = true;
    } else {
      Serial.println("Cooldown, not firing yet.");
    }
  } else {
    Serial.println("Target moved / out of fire range.");
  }

  delay(300); 
}



// ---------- Setup ----------
void setup() {
  Serial.begin(115200);

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  servoRadar.attach(SERVO_RADAR_PIN);
  servoAim.attach(SERVO_AIM_PIN);
  servoTrigger.attach(SERVO_TRIGGER_PIN);

  servoRadar.write(scanAngle);
  servoAim.write(aimAngleFor(scanAngle));
  servoTrigger.write(FIRE_REST_ANGLE);

  delay(500);
  Serial.println("Auto Turret Ready (LED + Buzzer enabled)");
}



// ---------- Main loop ----------
void loop() {
  
  servoRadar.write(scanAngle);
  delay(STEP_DELAY_MS);

  
  long d1 = readDistanceAvg(SAMPLES_PER_READ);
  long d2 = readDistanceAvg(SAMPLES_PER_READ);
  long d3 = readDistanceAvg(SAMPLES_PER_READ);

  long d = voteDistance(d1, d2, d3);

  // -------- SEND DATA TO PROCESSING FOR RADAR VISUALIZER --------
  // Show the voted distance, so the radar plots only targets that passed the 2-of-3 check
  // (a single noisy d1 used to flash on screen) and agrees with what the turret engages.
  long dispDist = d;
  if (dispDist < 0 || dispDist > MAX_DISTANCE_CM) {
    dispDist = 0;     // 0 = nothing in range
  }

  Serial.print("scan a=");
  Serial.print(scanAngle);
  Serial.print(" d=");
  Serial.println(dispDist);
  // ---------------------------------------------------------------

  
  Serial.print("angle=");
  Serial.print(scanAngle);
  Serial.print(" d1=");
  Serial.print(d1);
  Serial.print(" d2=");
  Serial.print(d2);
  Serial.print(" d3=");
  Serial.print(d3);
  Serial.print(" -> d=");
  Serial.println(d);

  
  if (d <= DETECT_DISTANCE_CM) {
    engageAtAngle(scanAngle, d);
  }

  
  scanAngle += scanDir * SCAN_STEP;

  if (scanAngle >= SCAN_MAX_ANGLE) {
    scanAngle = SCAN_MAX_ANGLE;
    scanDir = -1;
  } else if (scanAngle <= SCAN_MIN_ANGLE) {
    scanAngle = SCAN_MIN_ANGLE;
    scanDir = +1;
  }
}