package processing.core;

// Just enough of Processing's PApplet to compile Sky_Forge_Radar.pde on a PC and call its
// functions. Drawing calls do nothing; println goes to stdout.
public class PApplet {
  public static final float PI = (float) Math.PI;
  public static final float TWO_PI = (float) (2 * Math.PI);
  public int width = 1250, height = 700;

  public void size(int w, int h) { width = w; height = h; }
  // millis(): settable here so tests can move the clock.
  public int fakeMillis = 0;
  public int millis() { return fakeMillis; }
  public void smooth() {}
  public PFont createFont(String name, float size) { return new PFont(); }
  public void textFont(PFont f) {}
  public void textSize(float s) {}
  public float textWidth(String s) { return s.length() * 10; }
  public void text(String s, float x, float y) {}
  public void noStroke() {}
  public void noFill() {}
  public void stroke(float... c) {}
  public void fill(float... c) {}
  public void strokeWeight(float w) {}
  public void rect(float x, float y, float w, float h) {}
  public void line(float x1, float y1, float x2, float y2) {}
  public void arc(float x, float y, float w, float h, float a, float b) {}
  public void translate(float x, float y) {}
  public void pushMatrix() {}
  public void popMatrix() {}
  public static float cos(float a) { return (float) Math.cos(a); }
  public static float sin(float a) { return (float) Math.sin(a); }
  public static float radians(float d) { return d * PI / 180; }
  public static String trim(String s) { return s.trim(); }
  // Processing's int(String): 0 for anything that isn't a number, never an exception.
  public static int parseInt(String s) {
    try { return Integer.parseInt(s.trim()); } catch (NumberFormatException e) { return 0; }
  }
  public static void println(Object o) {
    System.out.println(o instanceof Object[] ? java.util.Arrays.toString((Object[]) o) : o);
  }
}
