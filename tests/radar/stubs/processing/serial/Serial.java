package processing.serial;

import processing.core.PApplet;

// A serial port that hands the sketch whatever line a test gives it.
public class Serial {
  public static String[] ports = new String[0];
  public String nextLine;

  public Serial() {}
  public Serial(PApplet parent, String name, int baud) {}
  public static String[] list() { return ports; }
  public void bufferUntil(int c) {}
  public String readStringUntil(int c) { return nextLine; }
}
