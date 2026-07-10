// M5PaperS3 - card / clock / wifi-setup screens with swipe navigation.
#include <LittleFS.h>
#include <Preferences.h>
#include <SD.h>
#include <SPI.h>
#include <WiFi.h>
#include <M5Unified.h>
#include <epdiy.h>
#include <time.h>

#include "screens/clock_screen.h"
#include "screens/wifi_setup_screen.h"

enum Screen : uint8_t { kCard = 0, kClock = 1, kWifi = 2 };
static Screen s_current    = kCard;
static Screen s_prevScreen = kCard;   // screen to return to from WiFi setup
static bool   s_dirty = true;

// Long-press tracking for entering/leaving the WiFi setup screen.
static const unsigned long kLongPressMs = 1500;
static unsigned long s_touchStartMs     = 0;
static bool          s_longPressFired   = false;

// Fallback: seed RTC from compile time so the clock is roughly correct even
// before NTP has ever synced. __DATE__ = "Mmm dd yyyy", __TIME__ = "HH:MM:SS".
static void setRtcFromCompile() {
  static const char months[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
  char mon[4] = {__DATE__[0], __DATE__[1], __DATE__[2], 0};
  const char* p = strstr(months, mon);
  int mm = p ? (int)((p - months) / 3 + 1) : 1;
  int day   = atoi(__DATE__ + 4);
  int year  = atoi(__DATE__ + 7);
  int hh    = atoi(__TIME__);
  int mi    = atoi(__TIME__ + 3);
  int ss    = atoi(__TIME__ + 6);
  auto dt = M5.Rtc.getDateTime();
  dt.date.year    = (uint16_t)year;
  dt.date.month   = (uint8_t)mm;
  dt.date.date    = (uint8_t)day;
  dt.date.weekDay = 0;
  dt.time.hours   = (uint8_t)hh;
  dt.time.minutes = (uint8_t)mi;
  dt.time.seconds = (uint8_t)ss;
  M5.Rtc.setDateTime(dt);
}

// Try NTP sync using credentials stored in Preferences ("wifi" namespace).
// Sets RTC if successful. Silent if no creds or connection fails.
static void syncRtcFromNtp() {
  Preferences pref;
  pref.begin("wifi", true);
  String ssid = pref.getString("ssid", "");
  String pass = pref.getString("pass", "");
  pref.end();
  if (ssid.length() == 0) return;

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid.c_str(), pass.c_str());
  // Bounded wait so a bad cred doesn't hang boot forever.
  for (int i = 0; i < 10 && WiFi.status() != WL_CONNECTED; ++i) delay(500);
  if (WiFi.status() != WL_CONNECTED) {
    WiFi.disconnect(true);
    return;
  }

  configTzTime("JST-9", "ntp.nict.jp", "pool.ntp.org");
  struct tm ti;
  if (getLocalTime(&ti, 5000)) {
    auto dt = M5.Rtc.getDateTime();
    dt.date.year    = (uint16_t)(ti.tm_year + 1900);
    dt.date.month   = (uint8_t)(ti.tm_mon + 1);
    dt.date.date    = (uint8_t)ti.tm_mday;
    dt.date.weekDay = (uint8_t)ti.tm_wday;
    dt.time.hours   = (uint8_t)ti.tm_hour;
    dt.time.minutes = (uint8_t)ti.tm_min;
    dt.time.seconds = (uint8_t)ti.tm_sec;
    M5.Rtc.setDateTime(dt);
    Preferences p2;
    p2.begin("rtc", false);
    p2.putBool("trusted", true);
    p2.end();
  }
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
}

static void drawCard() {
  M5.Display.setRotation(2);
  M5.Display.setEpdMode(epd_mode_t::epd_quality);
  M5.Display.clearDisplay(WHITE);
  bool ok = M5.Display.drawPngFile(SD, "/card.png");
  if (!ok) ok = M5.Display.drawPngFile(LittleFS, "/card.png");
  if (!ok) {
    M5.Display.setTextColor(BLACK);
    M5.Display.setTextDatum(textdatum_t::middle_center);
    M5.Display.setFont(&fonts::Font0);
    M5.Display.setTextSize(3);
    M5.Display.drawString("No card.png", M5.Display.width() / 2,
                          M5.Display.height() / 2);
  }
  M5.Display.display();
}

static void redraw() {
  switch (s_current) {
    case kCard:  drawCard();                  break;
    case kClock: clock_screen::draw();        break;
    case kWifi:  wifi_setup_screen::enter();  break;
  }
  s_dirty = false;
}

void setup() {
  M5.begin();

  auto mosi = M5.getPin(m5::pin_name_t::sd_spi_mosi);
  auto miso = M5.getPin(m5::pin_name_t::sd_spi_miso);
  auto sclk = M5.getPin(m5::pin_name_t::sd_spi_sclk);
  auto cs   = M5.getPin(m5::pin_name_t::sd_spi_cs);
  SPI.begin(sclk, miso, mosi);
  SD.begin(cs, SPI, 4000000);
  LittleFS.begin();

  // If RTC has never been NTP-synced, seed it from the build time so the
  // clock is close to right out of the box. Once NTP succeeds once, we trust
  // the RTC (battery-backed) from then on.
  Preferences pref;
  pref.begin("rtc", true);
  bool trusted = pref.getBool("trusted", false);
  pref.end();
  if (!trusted) setRtcFromCompile();

  syncRtcFromNtp();
}

void loop() {
  M5.update();

  // Touch handling:
  //  - 1.5s long-press toggles into / out of the WiFi setup screen.
  //  - Flick (swipe) toggles between card and clock when on those screens.
  //  - Taps on the WiFi screen go to the on-screen keyboard.
  if (M5.Touch.getCount() > 0) {
    const auto& t = M5.Touch.getDetail();

    if (t.wasPressed()) {
      s_touchStartMs   = millis();
      s_longPressFired = false;
    }

    // Long-press: fire once after the threshold while still touching.
    if (!s_longPressFired && t.isPressed() &&
        millis() - s_touchStartMs >= kLongPressMs) {
      s_longPressFired = true;
      if (s_current == kWifi) {
        s_current = s_prevScreen;
      } else {
        s_prevScreen = s_current;
        s_current    = kWifi;
      }
      s_dirty = true;
    }

    // Swipe only on the non-WiFi screens (card <-> clock toggle).
    if (t.wasFlicked() && s_current != kWifi) {
      const int dx = t.distanceX();
      const int dy = t.distanceY();
      if (abs(dx) > abs(dy) && abs(dx) > 60) {
        s_current = (s_current == kCard) ? kClock : kCard;
        s_dirty   = true;
      }
    }

    // Tap on the WiFi screen -> keyboard hit-test.
    if (t.wasClicked() && s_current == kWifi && !s_longPressFired) {
      wifi_setup_screen::handleTap(t.x, t.y);
    }
  }

  // Clock auto-refresh once per minute.
  static int8_t lastMinute = -1;
  if (s_current == kClock) {
    int8_t m = M5.Rtc.getDateTime().time.minutes;
    if (m != lastMinute) {
      lastMinute = m;
      s_dirty    = true;
    }
  }

  if (s_dirty) redraw();
  delay(50);
}
