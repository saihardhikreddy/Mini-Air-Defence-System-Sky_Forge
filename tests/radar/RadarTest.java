import processing.serial.Serial;

// Checks the radar sketch's serial parser and port picker, compiled from the .pde by run.sh.
public class RadarTest {
  static int failures = 0;

  static void check(boolean ok, String what) {
    if (!ok) { System.out.println("FAIL " + what); failures++; }
  }

  static Sky_Forge_Radar.Reading feed(Sky_Forge_Radar radar, String line) {
    Serial port = new Serial();
    port.nextLine = line;
    radar.serialEvent(port);
    return radar.latest;
  }

  public static void main(String[] args) {
    Sky_Forge_Radar radar = new Sky_Forge_Radar();
    Sky_Forge_Radar.Reading r;

    // Nothing in range until the first reading
    check(radar.latest.angle == 0 && radar.latest.distance == radar.RANGE_CM, "starts empty");

    // A target line, with the Arduino's \r\n ending
    r = feed(radar, "scan a=90 d=15\r\n");
    check(r.angle == 90 && r.distance == 15, "scan a=90 d=15 -> 90 deg, 15 cm");

    // d=0 is the Arduino's "nothing in range": shown at the edge, not as a 0 cm target
    r = feed(radar, "scan a=45 d=0\r\n");
    check(r.angle == 45 && r.distance == radar.RANGE_CM, "d=0 -> out of range");
    r = feed(radar, "scan a=46 d=99\r\n");
    check(r.distance == radar.RANGE_CM, "past RANGE_CM -> out of range");

    // The firmware's other lines don't move the radar
    Sky_Forge_Radar.Reading before = radar.latest;
    for (String other : new String[] {
        "angle=45 d1=31 d2=31 d3=31 -> d=31\r\n", "ENGAGE at angle 45 dist=20\r\n",
        "Confirm dist=20\r\n", "FIRE!\r\n", "Auto Turret Ready (LED + Buzzer enabled)\r\n"}) {
      check(feed(radar, other) == before, "ignores " + other.trim());
    }
    // A line cut short (no d=) or none at all is skipped, not a crash
    check(feed(radar, "scan a=90\r\n") == before, "ignores a line without d=");
    check(feed(radar, null) == before, "ignores no line");

    // Serial noise in a field drops the line; it used to read as 0 and plot the target at 0 deg
    for (String noisy : new String[] {
        "scan a=9? d=15\r\n", "scan a= d=15\r\n", "scan a=-5 d=15\r\n", "scan a=190 d=15\r\n",
        "scan a=90 d=1x5\r\n", "scan a=99999999999 d=15\r\n"}) {
      check(feed(radar, noisy) == before, "ignores noisy " + noisy.trim());
    }
    // Fields in either order, and the sweep's end points
    r = feed(radar, "scan d=12 a=120\r\n");
    check(r.angle == 120 && r.distance == 12, "d before a -> 120 deg, 12 cm");
    check(feed(radar, "scan a=0 d=5\r\n").angle == 0, "a=0 is a real bearing");
    check(feed(radar, "scan a=180 d=5\r\n").angle == 180, "a=180 is a real bearing");

    // Port picking: the configured port, else a USB serial adapter, else the last listed
    String[] ports = {"COM1", "COM3", "COM11"};
    check("COM11".equals(radar.pickPort(ports, "COM11")), "keeps the configured port");
    check("COM3".equals(radar.pickPort(new String[] {"COM1", "COM3"}, "COM11")), "else the last COM port");
    check("/dev/ttyACM0".equals(radar.pickPort(new String[] {"/dev/ttyS0", "/dev/ttyACM0", "/dev/ttyS1"}, "COM11")),
          "Linux: the Arduino, not ttyS0");
    check("/dev/cu.usbmodem1101".equals(radar.pickPort(
              new String[] {"/dev/cu.Bluetooth-Incoming-Port", "/dev/cu.usbmodem1101"}, "COM11")),
          "macOS: the Arduino, not Bluetooth");
    check(radar.pickPort(new String[0], "COM11") == null, "no ports -> null");

    // A reading goes stale once the Arduino has been silent for SIGNAL_TIMEOUT_MS
    check(!radar.signalLost(radar.new Reading(0, 40, -1), 99999), "no reading yet is not 'lost'");
    radar.fakeMillis = 1000;
    feed(radar, "scan a=60 d=10\r\n");
    check(radar.latest.at == 1000, "a reading records when it arrived");
    radar.fakeMillis = 1000 + radar.SIGNAL_TIMEOUT_MS;
    radar.draw();
    check(!radar.SignalLost && radar.Distance == 10, "still live at the timeout");
    radar.fakeMillis = 1001 + radar.SIGNAL_TIMEOUT_MS;
    radar.draw();
    check(radar.SignalLost && radar.Distance == radar.RANGE_CM, "silent past the timeout -> lost, target hidden");
    feed(radar, "scan a=61 d=11\r\n");
    radar.draw();
    check(!radar.SignalLost && radar.Distance == 11, "a new reading brings it back");

    // setup() and draw() run (with no ports attached) without throwing
    radar.setup();
    radar.draw();
    check(radar.NoPort && radar.SignalLost, "no serial port -> 'No port', not 'Out of Range'");

    // With a port that opens, the radar waits for readings as usual
    Serial.ports = new String[] {"COM11"};
    Sky_Forge_Radar live = new Sky_Forge_Radar();
    live.setup();
    live.draw();
    check(!live.NoPort && !live.SignalLost, "an opened port is not 'No port'");
    check(!live.NoData, "no data yet is fine right after start");
    live.fakeMillis = live.SIGNAL_TIMEOUT_MS + 1;
    live.draw();
    check(live.NoData && live.Distance == live.RANGE_CM, "an open port that never sends -> 'No data'");
    feed(live, "scan a=90 d=20\r\n");
    live.draw();
    check(!live.NoData && live.Distance == 20, "the first reading clears 'No data'");
    Serial.ports = new String[0];

    if (failures > 0) { System.out.println(failures + " check(s) failed"); System.exit(1); }
    System.out.println("all radar checks passed");
  }
}
