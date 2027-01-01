// Shows PC stats sent by send-stats.ps1 over USB serial, one line per update:
//   cpu%,cpuTempC,gpu%,gpuTempC,ram%      (-1 = not available)
#include <Adafruit_ST7789.h>
#include <Fonts/FreeSansBold24pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <SPI.h>

// SCL and SDA are on the ESP32's default SPI pins, 18 and 23.
constexpr int PIN_CS = 15, PIN_DC = 2, PIN_RST = 4, PIN_BACKLIGHT = 32;
constexpr unsigned long STALE_MS = 5000;

constexpr uint16_t rgb(int r, int g, int b) { return (r & 0xF8) << 8 | (g & 0xFC) << 3 | b >> 3; }
constexpr uint16_t BACKGROUND = rgb(8, 10, 18), CARD = rgb(24, 28, 42), TRACK = rgb(52, 58, 80);
constexpr uint16_t TEXT = rgb(240, 244, 255), MUTED = rgb(140, 150, 175);
constexpr uint16_t CYAN = rgb(0, 200, 255), PURPLE = rgb(170, 100, 255), GREEN = rgb(60, 220, 140);
constexpr uint16_t AMBER = rgb(255, 180, 40), RED = rgb(255, 70, 80);

Adafruit_ST7789 tft(PIN_CS, PIN_DC, PIN_RST);
// Each card is drawn in memory and sent in one go, so the screen does not flicker.
GFXcanvas16 gaugeCard(152, 156), ramCard(312, 72);
unsigned long lastUpdate = 0;
bool live = false;

uint16_t blend(uint16_t from, uint16_t to, float amount) {
  auto mix = [&](int shift, int mask) {
    int a = from >> shift & mask, b = to >> shift & mask;
    return (int)(a + (b - a) * amount + 0.5f) << shift;
  };
  return mix(11, 31) | mix(5, 63) | mix(0, 31);
}

// How much of a pixel an arc with round ends covers. Angles run clockwise from the arc's start.
float arcCoverage(float dx, float dy, float angle, float sweep, float start, float radius, float half) {
  float distance = fabsf(hypotf(dx, dy) - radius);
  if (angle > sweep) {
    auto toEnd = [&](float a) { return hypotf(dx - radius * cosf(a), dy - radius * sinf(a)); };
    distance = min(toEnd(start), toEnd(start + sweep));
  }
  return constrain(half + 0.5f - distance, 0.0f, 1.0f);
}

void drawRing(GFXcanvas16 &c, int cx, int cy, int percent, uint16_t colour) {
  constexpr float RADIUS = 50, HALF = 6, START = 0.75f * PI, SWEEP = 1.5f * PI;
  constexpr int REACH = RADIUS + HALF + 1;
  for (int y = -REACH; y <= REACH; y++) {
    for (int x = -REACH; x <= REACH; x++) {
      if (fabsf(hypotf(x, y) - RADIUS) > HALF + 1) continue;
      float angle = fmodf(atan2f(y, x) - START + 2 * TWO_PI, TWO_PI);
      uint16_t pixel = blend(CARD, TRACK, arcCoverage(x, y, angle, SWEEP, START, RADIUS, HALF));
      if (percent > 0) pixel = blend(pixel, colour, arcCoverage(x, y, angle, SWEEP * percent / 100, START, RADIUS, HALF));
      c.drawPixel(cx + x, cy + y, pixel);
    }
  }
}

enum Align { LEFT, CENTRE, RIGHT };

void drawText(GFXcanvas16 &c, const GFXfont *font, const String &text, int x, int baseline, uint16_t colour, Align align) {
  int16_t x1, y1;
  uint16_t w, h;
  c.setFont(font);
  c.setTextColor(colour);
  c.getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
  c.setCursor(x - x1 - (align == CENTRE ? w / 2 : align == RIGHT ? w : 0), baseline);
  c.print(text);
}

String orDashes(int value) { return value < 0 ? String("--") : String(value); }

void startCard(GFXcanvas16 &c) {
  c.fillScreen(BACKGROUND);
  c.fillRoundRect(0, 0, c.width(), c.height(), 12, CARD);
}

void showGauge(int x, const char *name, int percent, int temp, uint16_t accent) {
  GFXcanvas16 &c = gaugeCard;
  startCard(c);
  drawText(c, &FreeSansBold9pt7b, name, 76, 21, MUTED, CENTRE);
  drawRing(c, 76, 87, percent, percent >= 85 ? RED : accent);
  drawText(c, &FreeSansBold24pt7b, orDashes(percent), 76, 99, TEXT, CENTRE);
  drawText(c, &FreeSansBold9pt7b, "%", 76, 119, MUTED, CENTRE);

  uint16_t tempColour = temp >= 85 ? RED : temp >= 70 ? AMBER : TEXT;
  drawText(c, &FreeSansBold12pt7b, orDashes(temp), 72, 147, tempColour, RIGHT);
  c.drawCircle(77, 133, 2, tempColour);  // the font has no degree sign
  drawText(c, &FreeSansBold12pt7b, "C", 82, 147, tempColour, LEFT);
  tft.drawRGBBitmap(x, 4, c.getBuffer(), c.width(), c.height());
}

void showRam(int percent) {
  GFXcanvas16 &c = ramCard;
  startCard(c);
  drawText(c, &FreeSansBold12pt7b, "RAM", 16, 32, MUTED, LEFT);
  drawText(c, &FreeSansBold12pt7b, orDashes(percent) + "%", 296, 32, TEXT, RIGHT);
  c.fillRoundRect(16, 44, 280, 14, 7, TRACK);
  // Never narrower than its rounded ends.
  if (percent > 0) c.fillRoundRect(16, 44, max(14, 280 * percent / 100), 14, 7, percent >= 85 ? RED : GREEN);
  tft.drawRGBBitmap(4, 164, c.getBuffer(), c.width(), c.height());
}

void showMessage(const char *text) {
  int16_t x1, y1;
  uint16_t w, h;
  tft.fillScreen(BACKGROUND);
  tft.setFont(&FreeSansBold12pt7b);
  tft.setTextColor(MUTED);
  tft.getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
  tft.setCursor((tft.width() - w) / 2, 126);
  tft.print(text);
}

void setup() {
  Serial.begin(115200);
  analogWrite(PIN_BACKLIGHT, 255);
  tft.init(240, 320);
  tft.invertDisplay(false);   // init() turns inversion on, which this panel does not need
  tft.setSPISpeed(20000000);  // conservative for loose jumper wires
  tft.setRotation(3);         // landscape, upside down to suit the case
  if (!gaugeCard.getBuffer() || !ramCard.getBuffer()) {
    showMessage("Out of memory");
    while (true) delay(1000);
  }
  showMessage("Waiting for PC...");
}

void loop() {
  String line = Serial.readStringUntil('\n');  // waits up to 1 s
  int cpu, cpuTemp, gpu, gpuTemp, ram;
  if (sscanf(line.c_str(), "%d,%d,%d,%d,%d", &cpu, &cpuTemp, &gpu, &gpuTemp, &ram) == 5) {
    cpu = constrain(cpu, -1, 100);
    gpu = constrain(gpu, -1, 100);
    ram = constrain(ram, -1, 100);
    if (!live) tft.fillScreen(BACKGROUND);
    live = true;
    lastUpdate = millis();
    showGauge(4, "CPU", cpu, cpuTemp, CYAN);
    showGauge(164, "GPU", gpu, gpuTemp, PURPLE);
    showRam(ram);
    Serial.printf("shown %d,%d,%d,%d,%d in %lu ms\n", cpu, cpuTemp, gpu, gpuTemp, ram, millis() - lastUpdate);
  } else if (live && millis() - lastUpdate > STALE_MS) {
    live = false;
    showMessage("No data from PC");
    Serial.println("no data");
  }
}
