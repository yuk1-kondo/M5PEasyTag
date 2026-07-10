// Clock screen for M5PaperS3 (540x960 e-ink, portrait)
//
// E-ink design notes:
//  - Pure black for the focal element (time), mid-gray for secondary text,
//    thin gray rules to separate sections. No dithering, no gradients.
//  - Generous vertical whitespace; the time is the only hero element.
//  - epd_quality gives the cleanest render; a once-per-minute refresh keeps
//    flicker unobtrusive.
#include "clock_screen.h"

#include <M5Unified.h>

namespace clock_screen {

static const char* kWeekdays[] = {
  "SUNDAY", "MONDAY", "TUESDAY", "WEDNESDAY",
  "THURSDAY", "FRIDAY", "SATURDAY"
};
static const char* kMonths[] = {
  "JANUARY", "FEBRUARY", "MARCH", "APRIL", "MAY", "JUNE",
  "JULY", "AUGUST", "SEPTEMBER", "OCTOBER", "NOVEMBER", "DECEMBER"
};

// 16-bit color constants:
//   WHITE  = 0xFFFF
//   BLACK  = 0x0000
//   0x8410 = mid-gray (~50%) for secondary text and rules

void draw() {
  auto dt = M5.Rtc.getDateTime();
  const int w = M5.Display.width();   // 540 (portrait)
  const int h = M5.Display.height();  // 960 (portrait)

  M5.Display.setRotation(2);  // portrait, matches the card screen
  M5.Display.setEpdMode(epd_mode_t::epd_quality);
  M5.Display.clearDisplay(WHITE);

  // ---------- Header: weekday + date + year ----------
  M5.Display.setTextDatum(textdatum_t::top_center);

  // Weekday (gray)
  M5.Display.setTextColor(0x8410);
  M5.Display.setFont(&fonts::FreeSansBold18pt7b);
  M5.Display.setTextSize(1);
  M5.Display.drawString(kWeekdays[dt.date.weekDay % 7], w / 2, 130);

  // Date (black, larger)
  M5.Display.setTextColor(BLACK);
  M5.Display.setFont(&fonts::FreeSans24pt7b);
  char dateBuf[48];
  snprintf(dateBuf, sizeof(dateBuf), "%s %d",
           kMonths[(dt.date.month - 1) % 12], dt.date.date);
  M5.Display.drawString(dateBuf, w / 2, 190);

  // Year (gray, small)
  M5.Display.setTextColor(0x8410);
  M5.Display.setFont(&fonts::FreeSans12pt7b);
  char yearBuf[8];
  snprintf(yearBuf, sizeof(yearBuf), "%d", dt.date.year);
  M5.Display.drawString(yearBuf, w / 2, 260);

  // ---------- Top rule ----------
  M5.Display.drawLine(80, 340, w - 80, 340, 0x8410);

  // ---------- Hero: time ----------
  // textSize(3) x FreeMonoBold24pt7b -> ~215px wide for "06:17", ~72px tall.
  // Comfortably fits 540-wide portrait with ~160px margin each side.
  M5.Display.setTextDatum(textdatum_t::middle_center);
  M5.Display.setTextColor(BLACK);
  M5.Display.setFont(&fonts::FreeMonoBold24pt7b);
  M5.Display.setTextSize(3);
  char timeBuf[8];
  snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d",
           dt.time.hours, dt.time.minutes);
  M5.Display.drawString(timeBuf, w / 2, h / 2);

  // ---------- Bottom rule ----------
  M5.Display.drawLine(80, h - 220, w - 80, h - 220, 0x8410);

  // ---------- Footer: battery ----------
  int level = M5.Power.getBatteryLevel();
  if (level < 0) level = 0;
  if (level > 100) level = 100;

  // Label (centered)
  M5.Display.setTextDatum(textdatum_t::top_center);
  M5.Display.setTextColor(BLACK);
  M5.Display.setFont(&fonts::FreeSansBold12pt7b);
  M5.Display.setTextSize(1);  // reset from the hero time's textSize(3)
  char batBuf[24];
  snprintf(batBuf, sizeof(batBuf), "BATTERY  %d%%", level);
  M5.Display.drawString(batBuf, w / 2, h - 180);

  // Bar
  const int barX = 100, barW = w - 200, barY = h - 120, barH = 20;
  M5.Display.drawRect(barX, barY, barW, barH, BLACK);
  int fillW = (barW - 4) * level / 100;
  if (fillW > 0) {
    M5.Display.fillRect(barX + 2, barY + 2, fillW, barH - 4, BLACK);
  }

  M5.Display.display();
}

}  // namespace clock_screen
