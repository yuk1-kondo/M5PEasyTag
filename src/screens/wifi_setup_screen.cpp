// On-device WiFi setup screen with QWERTY keyboard.
//
// Layout (540x960 portrait):
//   y= 0..60   title bar + status
//   y= 70..150  SSID field
//   y=160..240  Password field
//   y=260..280  status text
//   y=300..740  keyboard (4 rows x ~110px)
//   y=760..960  spacer / connect result
//
// Tap on a field to focus it; type on the keyboard. Connect attempts
// WiFi.begin with the entered values; on success it saves the credentials
// to Preferences ("wifi" namespace, keys "ssid"/"pass") and triggers an NTP
// sync so the clock screen picks up the correct time immediately.
#include "wifi_setup_screen.h"

#include <M5Unified.h>
#include <Preferences.h>
#include <WiFi.h>
#include <time.h>

namespace wifi_setup_screen {

enum Field : uint8_t { kSsid = 0, kPass = 1 };
enum Special : uint8_t {
  kNone = 0, kShift, kDel, kSpace, kConnect, kToggle123
};

static String s_ssid;
static String s_pass;
static Field  s_field    = kSsid;
static bool   s_shift    = false;
static bool   s_symbols  = false;   // 123/symbol mode
static String s_status   = "Tap SSID to begin";

// Keyboard geometry
static const int kRowH    = 108;
static const int kKeyGap  = 4;
static const int kKbdTopY = 300;

// ---- Layout of one row of uniform keys ----
struct RowLayout {
  int y;            // top of row
  int count;        // number of keys
  int keyW;         // uniform key width
  int x0;           // x of first key
};

// Compute a uniform row layout for `count` keys spanning most of the width.
static RowLayout uniformRow(int rowIdx, int count) {
  const int margin = 14;
  const int usable = 540 - margin * 2;
  int keyW = (usable - kKeyGap * (count - 1)) / count;
  int totalW = keyW * count + kKeyGap * (count - 1);
  int x0 = margin + (usable - totalW) / 2;
  return { kKbdTopY + rowIdx * (kRowH + kKeyGap), count, keyW, x0 };
}

// Hit-test helpers -------------------------------------------------------

struct KeyHit {
  bool valid;
  uint8_t special;
  char ch;
};

// Letters rows (stored lowercase; shift toggles uppercase) ----------------
static const char* kAlphaRow1 = "qwertyuiop";   // 10
static const char* kAlphaRow2 = "asdfghjkl";    // 9
static const char* kAlphaRow3 = "zxcvbnm";      // 7

static const char* kSymRow1 = "1234567890";     // 10
static const char* kSymRow2 = "-_.!@#$%&/";     // 10
static const char* kSymRow3 = "()*+=:;'\"";     // 9

// Row 3 is special: [SHIFT] [7 letters] [DEL] or [ABC] [7 syms] [DEL]
static KeyHit hitRow3(int x, int y) {
  KeyHit none{};
  if (y < kKbdTopY + 2 * (kRowH + kKeyGap) ||
      y >= kKbdTopY + 3 * (kRowH + kKeyGap))
    return none;

  // 3 segments: shift(70px), letters(variable), del(70px)
  const int shiftW = 80, delW = 80;
  const int margin = 14;
  // shift box
  if (x >= margin && x < margin + shiftW) {
    return { true, kShift, 0 };
  }
  // del box
  if (x >= 540 - margin - delW && x < 540 - margin) {
    return { true, kDel, 0 };
  }
  // middle letters
  const char* letters = s_symbols ? kSymRow3 : kAlphaRow3;
  int n = 7;
  int startMiddle = margin + shiftW + kKeyGap;
  int endMiddle   = 540 - margin - delW - kKeyGap;
  int middleW = endMiddle - startMiddle;
  int keyW = (middleW - kKeyGap * (n - 1)) / n;
  for (int i = 0; i < n; ++i) {
    int kx = startMiddle + i * (keyW + kKeyGap);
    if (x >= kx && x < kx + keyW) {
      return { true, kNone, letters[i] };
    }
  }
  return none;
}

// Row 4: [123/ABC] [space] [Connect]
static KeyHit hitRow4(int x, int y) {
  KeyHit none{};
  if (y < kKbdTopY + 3 * (kRowH + kKeyGap) ||
      y >= kKbdTopY + 4 * (kRowH + kKeyGap))
    return none;

  const int margin = 14;
  const int usable = 540 - margin * 2;
  const int togW   = 110;
  const int connW  = 150;
  const int spaceW = usable - togW - connW - kKeyGap * 2;

  int xTog   = margin;
  int xSpace = xTog + togW + kKeyGap;
  int xConn  = xSpace + spaceW + kKeyGap;

  if (x >= xTog && x < xTog + togW) return { true, kToggle123, 0 };
  if (x >= xSpace && x < xSpace + spaceW) return { true, kSpace, 0 };
  if (x >= xConn && x < xConn + connW) return { true, kConnect, 0 };
  return none;
}

static KeyHit hitTest(int x, int y) {
  KeyHit none{};

  // Row 1 (y in [top, top+rowH))
  if (y >= kKbdTopY && y < kKbdTopY + kRowH) {
    const char* row = s_symbols ? kSymRow1 : kAlphaRow1;
    int n = 10;
    auto rl = uniformRow(0, n);
    for (int i = 0; i < n; ++i) {
      int kx = rl.x0 + i * (rl.keyW + kKeyGap);
      if (x >= kx && x < kx + rl.keyW) return { true, kNone, row[i] };
    }
    return none;
  }
  // Row 2
  if (y >= kKbdTopY + (kRowH + kKeyGap) &&
      y < kKbdTopY + 2 * (kRowH + kKeyGap)) {
    const char* row = s_symbols ? kSymRow2 : kAlphaRow2;
    int n = s_symbols ? 10 : 9;
    auto rl = uniformRow(1, n);
    for (int i = 0; i < n; ++i) {
      int kx = rl.x0 + i * (rl.keyW + kKeyGap);
      if (x >= kx && x < kx + rl.keyW) return { true, kNone, row[i] };
    }
    return none;
  }
  // Row 3
  KeyHit r3 = hitRow3(x, y);
  if (r3.valid) return r3;

  // Row 4
  return hitRow4(x, y);
}

// Drawing ----------------------------------------------------------------

static void drawKey(int x, int y, int w, int h, const char* label,
                    bool highlight = false) {
  M5.Display.fillRect(x, y, w, h, highlight ? BLACK : WHITE);
  M5.Display.drawRect(x, y, w, h, BLACK);
  M5.Display.setTextDatum(textdatum_t::middle_center);
  M5.Display.setTextColor(highlight ? WHITE : BLACK);
  M5.Display.setFont(&fonts::FreeSansBold18pt7b);
  M5.Display.setTextSize(1);
  // Reset vertical alignment offset for the bigger font.
  M5.Display.drawString(label, x + w / 2, y + h / 2);
}

// Draw a single letter key, applying shift to the displayed glyph.
static void drawLetterKey(int x, int y, int w, int h, char c) {
  char show = s_shift ? (char)toupper((unsigned char)c) : c;
  char buf[2] = { show, 0 };
  drawKey(x, y, w, h, buf);
}

static void drawKeyboard() {
  // Row 1
  const char* row1 = s_symbols ? kSymRow1 : kAlphaRow1;
  {
    auto rl = uniformRow(0, 10);
    for (int i = 0; i < 10; ++i) {
      int kx = rl.x0 + i * (rl.keyW + kKeyGap);
      if (s_symbols) {
        char buf[2] = { row1[i], 0 };
        drawKey(kx, rl.y, rl.keyW, kRowH, buf);
      } else {
        drawLetterKey(kx, rl.y, rl.keyW, kRowH, row1[i]);
      }
    }
  }
  // Row 2
  {
    const char* row2 = s_symbols ? kSymRow2 : kAlphaRow2;
    int n = s_symbols ? 10 : 9;
    auto rl = uniformRow(1, n);
    for (int i = 0; i < n; ++i) {
      int kx = rl.x0 + i * (rl.keyW + kKeyGap);
      if (s_symbols) {
        char buf[2] = { row2[i], 0 };
        drawKey(kx, rl.y, rl.keyW, kRowH, buf);
      } else {
        drawLetterKey(kx, rl.y, rl.keyW, kRowH, row2[i]);
      }
    }
  }
  // Row 3: SHIFT letters DEL
  {
    int ry = kKbdTopY + 2 * (kRowH + kKeyGap);
    const int margin = 14;
    const int shiftW = 80, delW = 80;
    drawKey(margin, ry, shiftW, kRowH, s_shift ? "SHIFT" : "shift",
            s_shift);
    const char* letters = s_symbols ? kSymRow3 : kAlphaRow3;
    int n = 7;
    int startMiddle = margin + shiftW + kKeyGap;
    int endMiddle   = 540 - margin - delW - kKeyGap;
    int middleW = endMiddle - startMiddle;
    int keyW = (middleW - kKeyGap * (n - 1)) / n;
    for (int i = 0; i < n; ++i) {
      int kx = startMiddle + i * (keyW + kKeyGap);
      if (s_symbols) {
        char buf[2] = { letters[i], 0 };
        drawKey(kx, ry, keyW, kRowH, buf);
      } else {
        drawLetterKey(kx, ry, keyW, kRowH, letters[i]);
      }
    }
    drawKey(540 - margin - delW, ry, delW, kRowH, "DEL");
  }
  // Row 4: 123/ABC SPACE CONNECT
  {
    int ry = kKbdTopY + 3 * (kRowH + kKeyGap);
    const int margin = 14;
    const int usable = 540 - margin * 2;
    const int togW = 110, connW = 150;
    const int spaceW = usable - togW - connW - kKeyGap * 2;
    int xTog = margin;
    int xSpace = xTog + togW + kKeyGap;
    int xConn = xSpace + spaceW + kKeyGap;
    drawKey(xTog, ry, togW, kRowH, s_symbols ? "ABC" : "123",
            s_symbols);
    drawKey(xSpace, ry, spaceW, kRowH, "space");
    drawKey(xConn, ry, connW, kRowH, "CONNECT");
  }
}

static void drawFields() {
  // SSID field
  {
    int y = 80, h = 70, x = 40, w = 540 - 80;
    M5.Display.setTextDatum(textdatum_t::top_left);
    M5.Display.setTextColor(0x8410);
    M5.Display.setFont(&fonts::FreeSans9pt7b);
    M5.Display.setTextSize(1);
    M5.Display.drawString("SSID", x, y - 22);
    M5.Display.fillRect(x, y, w, h, WHITE);
    M5.Display.drawRect(x, y, w, h, s_field == kSsid ? BLACK : 0x8410);
    if (s_field == kSsid) {
      M5.Display.drawRect(x - 2, y - 2, w + 4, h + 4, BLACK);
    }
    M5.Display.setTextColor(BLACK);
    M5.Display.setFont(&fonts::FreeMonoBold18pt7b);
    M5.Display.setTextDatum(textdatum_t::middle_left);
    String shown = s_ssid;
    if (s_field == kSsid) shown += "_";
    M5.Display.drawString(shown, x + 10, y + h / 2);
  }
  // Password field
  {
    int y = 180, h = 70, x = 40, w = 540 - 80;
    M5.Display.setTextDatum(textdatum_t::top_left);
    M5.Display.setTextColor(0x8410);
    M5.Display.setFont(&fonts::FreeSans9pt7b);
    M5.Display.setTextSize(1);
    M5.Display.drawString("PASSWORD", x, y - 22);
    M5.Display.fillRect(x, y, w, h, WHITE);
    M5.Display.drawRect(x, y, w, h, s_field == kPass ? BLACK : 0x8410);
    if (s_field == kPass) {
      M5.Display.drawRect(x - 2, y - 2, w + 4, h + 4, BLACK);
    }
    M5.Display.setTextColor(BLACK);
    M5.Display.setFont(&fonts::FreeMonoBold18pt7b);
    M5.Display.setTextDatum(textdatum_t::middle_left);
    String masked;
    for (int i = 0; i < s_pass.length(); ++i) masked += '*';
    if (s_field == kPass) masked += "_";
    M5.Display.drawString(masked, x + 10, y + h / 2);
  }
}

static void drawTitleAndStatus() {
  // Title
  M5.Display.setTextDatum(textdatum_t::top_left);
  M5.Display.setTextColor(BLACK);
  M5.Display.setFont(&fonts::FreeSansBold18pt7b);
  M5.Display.setTextSize(1);
  M5.Display.drawString("WiFi Setup", 20, 20);

  // Status
  M5.Display.setTextDatum(textdatum_t::top_right);
  M5.Display.setTextColor(0x8410);
  M5.Display.setFont(&fonts::FreeSans9pt7b);
  M5.Display.drawString(s_status, 540 - 20, 24);
}

static void redrawFast() {
  M5.Display.setRotation(2);
  M5.Display.setEpdMode(epd_mode_t::epd_fast);
  M5.Display.clearDisplay(WHITE);
  drawTitleAndStatus();
  drawFields();
  drawKeyboard();
  M5.Display.display();
}

// Fast partial refresh of just the input fields area (top of the screen).
// Used on every keystroke so typing stays responsive; the keyboard itself
// does not need to be redrawn for character input.
static const int kFieldsY = 55;
static const int kFieldsH = 215;  // covers SSID label + box + PASS label + box

static void redrawFieldsOnly() {
  M5.Display.setRotation(2);
  M5.Display.setEpdMode(epd_mode_t::epd_fast);
  M5.Display.fillRect(0, kFieldsY, 540, kFieldsH, WHITE);
  drawFields();
  M5.Display.display(0, kFieldsY, 540, kFieldsH);
}

// Status line + fields (used on connect attempts where status changes).
static void redrawStatusAndFields() {
  M5.Display.setRotation(2);
  M5.Display.setEpdMode(epd_mode_t::epd_fast);
  M5.Display.fillRect(0, 15, 540, kFieldsY + kFieldsH - 15, WHITE);
  drawTitleAndStatus();
  drawFields();
  M5.Display.display(0, 15, 540, kFieldsY + kFieldsH - 15);
}

// ---- Connect logic ----

static bool tryConnect() {
  if (s_ssid.length() == 0) {
    s_status = "SSID is empty";
    return false;
  }
  s_status = "Connecting...";
  redrawFast();

  WiFi.disconnect(true);
  WiFi.mode(WIFI_STA);
  WiFi.begin(s_ssid.c_str(), s_pass.c_str());

  // Wait up to 15 seconds.
  for (int i = 0; i < 15; ++i) {
    if (WiFi.status() == WL_CONNECTED) {
      // Save credentials.
      Preferences pref;
      pref.begin("wifi", false);
      pref.putString("ssid", s_ssid);
      pref.putString("pass", s_pass);
      pref.end();

      // NTP sync (JST).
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
      s_status = "Connected!";
      return true;
    }
    delay(1000);
  }
  s_status = "Failed - check creds";
  WiFi.disconnect(true);
  return false;
}

// ---- Public API ----

void enter() {
  s_status = "Tap SSID to begin";
  M5.Display.setRotation(2);
  M5.Display.setEpdMode(epd_mode_t::epd_quality);
  M5.Display.clearDisplay(WHITE);
  drawTitleAndStatus();
  drawFields();
  drawKeyboard();
  M5.Display.display();
}

bool handleTap(int x, int y) {
  // Field taps change focus (only fields need redrawing).
  if (y >= 80 && y < 150) {
    s_field = kSsid;
    redrawFieldsOnly();
    return false;
  }
  if (y >= 180 && y < 250) {
    s_field = kPass;
    redrawFieldsOnly();
    return false;
  }

  // Keyboard hit-test.
  KeyHit k = hitTest(x, y);
  if (!k.valid) return false;

  String* target = (s_field == kSsid) ? &s_ssid : &s_pass;

  switch (k.special) {
    case kNone: {
      // Lowercase by default; SHIFT applies uppercase (alpha mode only).
      char c = k.ch;
      if (!s_symbols && s_shift) c = (char)toupper((unsigned char)c);
      if (target->length() < 40) {
        target->concat(c);
      }
      // Shift is "one-shot" like a phone keyboard.
      if (s_shift) s_shift = false;
      redrawFieldsOnly();
      break;
    }
    case kShift:
      s_shift = !s_shift;
      redrawFast();   // keyboard needs to show uppercase glyphs
      break;
    case kToggle123:
      s_symbols = !s_symbols;
      s_shift = false;
      redrawFast();   // keyboard layout changes
      break;
    case kDel:
      if (target->length() > 0) target->remove(target->length() - 1);
      redrawFieldsOnly();
      break;
    case kSpace:
      if (target->length() < 40) target->concat(' ');
      redrawFieldsOnly();
      break;
    case kConnect:
      tryConnect();
      redrawStatusAndFields();
      return false;
  }
  return false;
}

}  // namespace wifi_setup_screen
