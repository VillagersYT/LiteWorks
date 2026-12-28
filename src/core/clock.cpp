#include "core/clock.h"

#include "core/mathx.h"
#include "platform/platform.h"

namespace lw {

static constexpr int64_t kDayMs = 86400000;

// Algorithmes de H. Hinnant (calendrier grégorien proleptique).
int64_t daysFromCivil(int y, int m, int d) {
  y -= m <= 2;
  int64_t era = (y >= 0 ? y : y - 399) / 400;
  int64_t yoe = y - era * 400;
  int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

void civilFromDays(int64_t z, int& y, int& m, int& d) {
  z += 719468;
  int64_t era = (z >= 0 ? z : z - 146096) / 146097;
  int64_t doe = z - era * 146097;
  int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  int64_t mp = (5 * doy + 2) / 153;
  d = (int)(doy - (153 * mp + 2) / 5 + 1);
  m = (int)(mp < 10 ? mp + 3 : mp - 9);
  y = (int)(yoe + era * 400) + (m <= 2);
}

int daysInMonth(int year, int month) {
  static const int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
  return month == 2 && leap ? 29 : kDays[(month - 1) % 12];
}

const char* weekdayName(int weekday) {
  static const char* const kNames[7] = {"dimanche", "lundi", "mardi", "mercredi", "jeudi", "vendredi", "samedi"};
  return kNames[((weekday % 7) + 7) % 7];
}

const char* monthName(int month) {
  static const char* const kNames[12] = {"janvier", "février", "mars",      "avril",   "mai",      "juin",
                                         "juillet", "août",    "septembre", "octobre", "novembre", "décembre"};
  return kNames[clamp(month, 1, 12) - 1];
}

static void put2(char*& p, int v) {
  *p++ = (char)('0' + v / 10 % 10);
  *p++ = (char)('0' + v % 10);
}

int formatHourMinute(char* out, const DateTime& t, const ClockSettings& s) {
  int h = t.hour;
  if (s.format12) {
    h %= 12;
    if (h == 0) h = 12;
  }
  char* p = out;
  if (h >= 10 || s.leadingZero) {
    put2(p, h);
  } else {
    *p++ = (char)('0' + h);
  }
  *p++ = ':';
  put2(p, t.minute);
  *p = 0;
  return (int)(p - out);
}

static void append(char*& p, char* end, const char* s) {
  while (*s && p < end - 1) *p++ = *s++;
}

static void appendInt(char*& p, char* end, int v, int width) {
  char digits[8];
  int d = 0;
  do {
    digits[d++] = (char)('0' + v % 10);
    v /= 10;
  } while ((v > 0 || d < width) && d < 7);
  while (d > 0 && p < end - 1) *p++ = digits[--d];
}

void formatDate(char* out, int capacity, const DateTime& t, int style) {
  char* p = out;
  char* end = out + capacity;
  if (style == 1) {
    append(p, end, weekdayName(t.weekday));
    append(p, end, " ");
    appendInt(p, end, t.day, 1);
    append(p, end, " ");
    append(p, end, monthName(t.month));
  } else if (style == 2) {
    appendInt(p, end, t.day, 2);
    append(p, end, "/");
    appendInt(p, end, t.month, 2);
    append(p, end, "/");
    appendInt(p, end, t.year, 4);
  } else if (style == 3) {
    appendInt(p, end, t.year, 4);
    append(p, end, "-");
    appendInt(p, end, t.month, 2);
    append(p, end, "-");
    appendInt(p, end, t.day, 2);
  }
  *p = 0;
}

static int64_t toEpochMs(const DateTime& t) {
  return (daysFromCivil(t.year, t.month, t.day) * 86400 + t.hour * 3600 + t.minute * 60 + t.second) * 1000 +
         t.millis;
}

// Date et heure de compilation (__DATE__ = "Nov  4 2026", __TIME__ = "11:49:00").
static DateTime buildTime() {
  const char* date = __DATE__;
  const char* time = __TIME__;
  static const char kMonths[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
  DateTime t{};
  t.month = 1;
  for (int i = 0; i < 12; i++) {
    if (date[0] == kMonths[i * 3] && date[1] == kMonths[i * 3 + 1] && date[2] == kMonths[i * 3 + 2]) t.month = i + 1;
  }
  t.day = (date[4] == ' ' ? 0 : date[4] - '0') * 10 + (date[5] - '0');
  t.year = (date[7] - '0') * 1000 + (date[8] - '0') * 100 + (date[9] - '0') * 10 + (date[10] - '0');
  t.hour = (time[0] - '0') * 10 + (time[1] - '0');
  t.minute = (time[3] - '0') * 10 + (time[4] - '0');
  t.second = (time[6] - '0') * 10 + (time[7] - '0');
  return t;
}

void Clock::init() {
  int64_t wall;
  m_wall = platform::wallClockMs(wall);
  m_offsetMs = m_wall ? 0 : toEpochMs(buildTime()) - sourceMs();
  m_stale = !m_wall;  // heure de compilation : à vérifier (la sauvegarde peut mieux faire)
}

int64_t Clock::sourceMs() const {
  int64_t ms;
  if (m_wall && platform::wallClockMs(ms)) return ms;
  return platform::millis();
}

DateTime Clock::now() const {
  int64_t ms = sourceMs() + m_offsetMs;
  int64_t days = ms >= 0 ? ms / kDayMs : (ms - kDayMs + 1) / kDayMs;
  int64_t rest = ms - days * kDayMs;
  DateTime t;
  civilFromDays(days, t.year, t.month, t.day);
  t.hour = (int)(rest / 3600000);
  t.minute = (int)(rest / 60000 % 60);
  t.second = (int)(rest / 1000 % 60);
  t.millis = (int)(rest % 1000);
  t.weekday = (int)((days % 7 + 11) % 7);  // 1970-01-01 était un jeudi
  return t;
}

void Clock::set(const DateTime& dt) {
  m_offsetMs = toEpochMs(dt) - sourceMs();
  m_stale = false;
}

}  // namespace lw
