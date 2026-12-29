import processing.serial.*;

Serial myPort;
PFont f;

// The screen shows 0..RANGE_CM; one scale for the rings, their labels and the red target line.
final int RANGE_CM = 40;
float pxPerCm() { return (height - height * 0.1666) / RANGE_CM; }

// One reading from the Arduino. serialEvent runs on the serial thread and draw() on the animation
// thread; publishing angle and distance as two separate volatile ints let draw() pick up a new
// distance with the previous angle (or the text and the red line from different readings), so a
// target flashed at the wrong bearing for a frame. Now each reading is one object, swapped in whole.
class Reading {
  final int angle, distance;
  final int at;  // millis() when it arrived; -1 for the placeholder before the first reading
  Reading(int angle, int distance, int at) { this.angle = angle; this.distance = distance; this.at = at; }
}
volatile Reading latest = new Reading(0, RANGE_CM, -1);  // nothing in range until the first reading

// The Arduino sends a scan line every few ms; even a full engage (aim, confirm, fire, settle) is
// under 1.5 s. Longer than this with no reading means the board reset or the cable came out.
// The radar used to keep showing the last target, frozen, as if it were still there.
final int SIGNAL_TIMEOUT_MS = 3000;
boolean signalLost(Reading r, int now) { return r.at >= 0 && now - r.at > SIGNAL_TIMEOUT_MS; }
boolean SignalLost = false;
// No serial port could be opened at all (none listed, or the open failed). The screen used to say
// "Out of Range" forever, as if the radar were scanning an empty sky.
boolean NoPort = false;
// The port opened but no reading has ever arrived, SIGNAL_TIMEOUT_MS after start: usually the
// wrong port (pickPort's fallback is a guess) or a baud rate other than 115200. The screen used to
// say "Out of Range" forever, as if the Arduino were scanning an empty sky.
boolean noData(Reading r, int now) { return r.at < 0 && now > SIGNAL_TIMEOUT_MS; }
boolean NoData = false;
// This frame's copy of latest, taken once at the top of draw().
int Angle = 0;
int Distance = RANGE_CM;
float pixsDistance;

String portName = "COM11";   

void setup() {
  size(1250, 700);
  smooth();
  f = createFont("Arial Bold", 30);
  textFont(f);

  String[] ports = Serial.list();
  println("Available serial ports:");
  println(ports);

  String picked = pickPort(ports, portName);
  if (picked != null && !picked.equals(portName)) {
    println("Port " + portName + " not found. Auto-selecting: " + picked);
    portName = picked;
  }

  NoPort = true;
  if (ports.length > 0) {
    try {
      myPort = new Serial(this, portName, 115200); 
      myPort.bufferUntil('\n');
      NoPort = false;
      println("Successfully connected to serial port: " + portName);
    } catch (Exception e) {
      println("Failed to open serial port " + portName + ": " + e.getMessage());
    }
  } else {
    println("WARNING: No serial ports detected. Connect Arduino and restart radar sketch.");
  }
}

// The port to open: the configured one if it is there, else the first that looks like a USB
// serial adapter (the Arduino), else the last one listed. Taking the first port used to pick
// /dev/ttyS0 on Linux, a Bluetooth port on macOS and the built-in COM1 on many Windows PCs,
// none of them the Arduino, so the radar stayed blank.
String pickPort(String[] ports, String wanted) {
  if (ports.length == 0) return null;
  for (String p : ports) if (p.equals(wanted)) return p;
  for (String p : ports) {
    String l = p.toLowerCase();
    if (l.contains("usbmodem") || l.contains("usbserial") || l.contains("ttyacm") || l.contains("ttyusb")
        || l.contains("wchusbserial")) return p;
  }
  return ports[ports.length - 1];   // on Windows a newly plugged-in board gets the highest COM number
}

void draw() {
  Reading r = latest;
  Angle = r.angle;
  SignalLost = NoPort || signalLost(r, millis());
  NoData = !NoPort && noData(r, millis());
  Distance = SignalLost ? RANGE_CM : r.distance;  // no red line for a target we can't see any more

  noStroke();
  fill(0, 25);
  rect(0, 0, width, height);

  fill(98, 245, 31);
  greenMesh();
  radarArea();
  infoText();
  greenLine();
  redLine();
}

// ================= SERIAL PARSER =================
void serialEvent(Serial port) {
  String line = port.readStringUntil('\n');
  if (line == null) return;

  line = trim(line);

  // Expected: "scan a=90 d=34"
  if (!line.startsWith("scan")) return;

  // Fields are read by name, in any order. Processing's int() turns anything that isn't a number
  // into 0, so serial noise such as "scan a=9? d=15" used to plot the target at 0 degrees, the
  // wrong side of the screen. A field that isn't a plain whole number, or a bearing outside the
  // servo's 0..180 sweep, now drops the line instead.
  int a = -1, d = -1;
  for (String tok : line.split(" ")) {
    if (tok.startsWith("a=")) a = wholeNumber(tok.substring(2));
    else if (tok.startsWith("d=")) d = wholeNumber(tok.substring(2));
  }
  if (a < 0 || a > 180 || d < 0) {
    if (line.contains("a=") && line.contains("d=")) println("Parser error: " + line);
    return;
  }

  // The Arduino sends d=0 when nothing is in range.
  if (d == 0 || d > RANGE_CM) d = RANGE_CM;

  // Publish one finished reading: serialEvent runs on the serial thread while draw() reads it.
  latest = new Reading(a, d, millis());
}

// The value of a field like "90": digits only (at most 6), else -1.
int wholeNumber(String s) {
  if (s.length() == 0 || s.length() > 6) return -1;
  for (int i = 0; i < s.length(); i++) {
    if (s.charAt(i) < '0' || s.charAt(i) > '9') return -1;
  }
  return int(s);
}

// ================= VISUAL ELEMENTS =================
void greenMesh() {
  pushMatrix();
  stroke(98, 245, 31);
  strokeWeight(2);
  translate(width / 2, height - height * 0.074);

  line(-width / 2, 0, width / 2, 0);

  for (int angle = 30; angle <= 150; angle += 30) {
    line(0, 0,
         (-width / 2) * cos(radians(angle)),
         (-width / 2) * sin(radians(angle)));
  }
  popMatrix();
}

void radarArea() {
  pushMatrix();
  translate(width / 2, height - height * 0.074);
  noFill();
  stroke(98, 245, 31);
  strokeWeight(2);

  // One ring every 10 cm, at the same scale as the target line. (The old fixed sizes put the
  // rings labelled 10/20/30 cm at about 13/22/31 cm, so a target at the 30 cm firing range
  // looked like it was inside the 30 cm ring.)
  for (int cm = 10; cm <= RANGE_CM; cm += 10) {
    float d = 2 * cm * pxPerCm();
    arc(0, 0, d, d, PI, TWO_PI);
  }
  popMatrix();
}

void greenLine() {
  pushMatrix();
  stroke(30, 250, 60);
  strokeWeight(9);
  translate(width / 2, height - height * 0.074);

  line(0, 0,
       (height - height * 0.12) * cos(radians(Angle)),
       -(height - height * 0.12) * sin(radians(Angle)));
  popMatrix();
}

void redLine() {
  pushMatrix();
  translate(width / 2, height - height * 0.074);
  strokeWeight(9);

  pixsDistance = Distance * pxPerCm();

  if (Distance < RANGE_CM) {
    stroke(255, 10, 10);
    line(pixsDistance * cos(radians(Angle)),
         -pixsDistance * sin(radians(Angle)),
         (width - width * 0.505) * cos(radians(Angle)),
         -(width - width * 0.505) * sin(radians(Angle)));
  }
  popMatrix();
}

void infoText() {
  fill(0);
  noStroke();
  rect(0, height - height * 0.0648, width, height);

  fill(98, 245, 31);
  textSize(25);

  // Each label sits just inside its ring, on the right-hand baseline.
  for (int cm = 10; cm <= RANGE_CM; cm += 10) {
    text(cm + "cm", width / 2 + cm * pxPerCm() - textWidth(cm + "cm") - 6, height - height * 0.0833);
  }

  textSize(30);
  text("Angle: " + Angle + " °", width - width * 0.48, height - height * 0.0277);

  if (NoPort) {
    text("Distance: No port", width - width * 0.26, height - height * 0.0277);
  } else if (NoData) {
    text("Distance: No data", width - width * 0.26, height - height * 0.0277);
  } else if (SignalLost) {
    text("Distance: No signal", width - width * 0.26, height - height * 0.0277);
  } else if (Distance < RANGE_CM) {
    text("Distance: " + Distance + " cm", width - width * 0.26, height - height * 0.0277);
  } else {
    text("Distance: Out of Range", width - width * 0.26, height - height * 0.0277);
  }
}
