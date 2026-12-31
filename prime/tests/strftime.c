/* strftime.c: strftime() and wcsftime(), which write a date and time as text */

#include "test.h"
#include <locale.h>
#include <malloc.h>
#include <wchar.h>

/* The year, month, day etc. of a struct tm for UTC */
#define TM(year, month, day, hour, minute, second) \
  make_tm ((year) - 1900, (month) - 1, day, hour, minute, second)

/* Return a struct tm that also has the right tm_wday and tm_yday. */
static struct tm
make_tm (int tm_year, int tm_mon, int tm_mday, int tm_hour, int tm_min,
	 int tm_sec)
{
  struct tm tm = { .tm_year = tm_year, .tm_mon = tm_mon, .tm_mday = tm_mday,
		   .tm_hour = tm_hour, .tm_min = tm_min, .tm_sec = tm_sec };
  timegm (&tm);
  return tm;
}

/* Whether strftime() and wcsftime() write that, also if there is only just
   enough space for it, and nothing behind it */
static bool
writes (const struct tm *tm, const char *format, const char *expected)
{
  size_t length = strlen (expected), wide_length = mbstowcs (NULL, expected, 0);
  char result[200];
  wchar_t wide[200], wide_format[100], wide_expected[200];
  CHECK (mbstowcs (wide_format, format, 100) < 100);
  CHECK (mbstowcs (wide_expected, expected, 200) < 199);
  for (int space = 0; space < 100; space += 99)
    {
      memset (result, 'x', sizeof result);
      wmemset (wide, L'x', 200);
      if (strftime (result, length + 1 + space, format, tm) != length
	  || strcmp (result, expected) != 0 || result[length + 1] != 'x')
	{
	  result[sizeof result - 1] = 0;
	  fprintf (stderr, "        %s: \"%s\", not \"%s\"\n", format,
		   result, expected);
	  return false;
	}
      if (wcsftime (wide, wide_length + 1 + space, wide_format, tm)
	  != wide_length
	  || wcscmp (wide, wide_expected) != 0 || wide[wide_length + 1] != 'x')
	{
	  wide[199] = 0;
	  fprintf (stderr, "        %s: L\"%ls\", not L\"%ls\"\n", format,
		   wide, wide_expected);
	  return false;
	}
    }
  return true;
}

static void
set_zone (const char *zone)
{
  CHECK (setenv ("TZ", zone, 1) == 0);
  tzset ();
}

/* Use a locale.  Cygwin has all of them, but Linux only what is installed. */
static void
use_locale (const char *name)
{
  if (!setlocale (LC_ALL, name))
    {
#ifdef __CYGWIN__
      CHECK (!"setlocale");
#endif
      SKIP ("This system doesn't have that locale");
    }
}

/*** Conversions ***/

TEST (conversions, 10, "each conversion writes the right field")
{
  static const char *const cases[][2] = {
    { "", "" }, { "text\n", "text\n" }, { "%%", "%" }, { "%n%t", "\n\t" },
    { "%a %A", "Mon Monday" }, { "%b %B %h", "Jan January Jan" },
    { "%c", "Mon Jan  5 07:08:09 2026" }, { "%C", "20" }, { "%d", "05" },
    { "%D", "01/05/26" }, { "%e", " 5" }, { "%F", "2026-01-05" },
    { "%g", "26" }, { "%G", "2026" }, { "%H", "07" }, { "%I", "07" },
    { "%j", "005" }, { "%k", " 7" }, { "%l", " 7" }, { "%m", "01" },
    { "%M", "08" }, { "%p %P", "AM am" }, { "%r", "07:08:09 AM" },
    { "%R", "07:08" }, { "%S", "09" }, { "%T", "07:08:09" }, { "%u", "1" },
    { "%U", "01" }, { "%V", "02" }, { "%w", "1" }, { "%W", "01" },
    { "%x", "01/05/26" }, { "%X", "07:08:09" }, { "%y", "26" },
    { "%Y", "2026" }, { "%04Y", "2026" }, { "%06Y", "002026" },
    { "%012F", "002026-01-05" }, { "%Ex %EY %Od", "01/05/26 2026 05" }
  };
  struct tm tm = TM (2026, 1, 5, 7, 8, 9);
  for (size_t i = 0; i < sizeof cases / sizeof *cases; i++)
    {
      CHECK (writes (&tm, cases[i][0], cases[i][1]));
    }
}

/* Call strftime() and wcsftime() with all sizes that are too small. */
static bool
respects_size (const struct tm *tm, const char *format)
{
  char result[200];
  wchar_t wide[200], wide_format[100];
  CHECK (mbstowcs (wide_format, format, 100) < 100);
  size_t length = strftime (result, 200, format, tm);
  size_t wide_length = wcsftime (wide, 200, wide_format, tm);
  CHECK (length > 0 && wide_length > 0);
  for (size_t size = 1; size <= length; size++)
    {
      memset (result, 'x', sizeof result);
      if (strftime (result, size, format, tm) != 0 || result[size] != 'x')
	{
	  return false;
	}
    }
  for (size_t size = 1; size <= wide_length; size++)
    {
      wmemset (wide, L'x', 200);
      if (wcsftime (wide, size, wide_format, tm) != 0 || wide[size] != L'x')
	{
	  return false;
	}
    }
  return true;
}

TEST (no_space, 10, "strftime() returns 0 if the result doesn't fit")
{
  static const char *const formats[] = {
    "text", "%a", "%c", "%F", "%s", "%Y", "%z", "%Z", "%%%%", "%H:%M"
  };
  set_zone ("EST5EDT,M3.2.0,M11.1.0");
  time_t t = 1000000000;
  struct tm *tm = localtime (&t);
  for (size_t i = 0; i < sizeof formats / sizeof *formats; i++)
    {
      CHECK (respects_size (tm, formats[i]));
    }
}

FIX (zero_size, 10, "strftime() with a size of 0 writes nothing, and returns 0")
{
  struct tm tm = TM (2026, 1, 5, 7, 8, 9);
  const volatile size_t zero = 0;
  char result[] = "xxx";
  wchar_t wide[] = L"xxx";
  CHECK (strftime (result, zero, "ab%a%n", &tm) == 0);
  CHECK (strcmp (result, "xxx") == 0);
  CHECK (wcsftime (wide, zero, L"ab%a%n", &tm) == 0);
  CHECK (wcscmp (wide, L"xxx") == 0);
}

FIX (huge_size, 10, "strftime() accepts any size")
{
  struct tm tm = TM (2026, 1, 5, 7, 8, 9);
  const volatile size_t size = SIZE_MAX;
  char result[100];
  wchar_t wide[100];
  CHECK (strftime (result, size, "%a %H %F", &tm) == 17);
  CHECK (strcmp (result, "Mon 07 2026-01-05") == 0);
  CHECK (wcsftime (wide, size / sizeof *wide, L"%a %H %F", &tm) == 17);
  CHECK (wcscmp (wide, L"Mon 07 2026-01-05") == 0);
}

FIX (seconds, 10, "%s writes what mktime() returns")
{
  static const time_t times[] = {
    0, 1717261200, 1735000000, -1, -100000000, -10000000000, 200000000000000
  };
  char expected[30];
  set_zone ("EST5EDT,M3.2.0,M11.1.0");
  for (size_t i = 0; i < sizeof times / sizeof *times; i++)
    {
      struct tm *tm = localtime (&times[i]);
      snprintf (expected, sizeof expected, "%lld", (long long) times[i]);
      CHECK (tm && writes (tm, "%s", expected));
    }

  /* From strptime(), or a program that only knows the date and time */
  struct tm tm = { .tm_year = 124, .tm_mon = 5, .tm_mday = 1, .tm_hour = 12 };
  CHECK (writes (&tm, "%s", "1717261200"));
  tm.tm_isdst = -1;
  CHECK (writes (&tm, "%s", "1717257600"));
}

FIX (year_zero, 10, "%Y and %G write a year of 0")
{
  struct tm tm = TM (0, 1, 5, 7, 8, 9);
  CHECK (writes (&tm, "%Y", "0"));
  CHECK (writes (&tm, "%G", "0"));
  CHECK (writes (&tm, "%c", "Wed Jan  5 07:08:09 0"));
  CHECK (writes (&tm, "%4Y %04Y", "0000 0000"));
}

TEST (short_years, 10, "%Y and %G only add zeros to a year with a width")
{
  struct tm tm = TM (7, 3, 1, 7, 8, 9);
  CHECK (writes (&tm, "%Y %G", "7 7"));
  CHECK (writes (&tm, "%4Y %06G", "0007 000007"));
  tm = TM (-4, 3, 1, 7, 8, 9);
  CHECK (writes (&tm, "%Y %G", "-4 -4"));
  CHECK (writes (&tm, "%4Y %06G", "-004 -00004"));
}

FIX (full_date, 10, "%F without a width is the same as %Y-%m-%d")
{
  struct tm tm = TM (12345, 1, 2, 7, 8, 9);
  CHECK (writes (&tm, "%F", "12345-01-02"));
  tm = TM (270, 1, 2, 7, 8, 9);
  CHECK (writes (&tm, "%F", "270-01-02"));
  CHECK (writes (&tm, "%010F", "0270-01-02"));
  CHECK (writes (&tm, "%013F", "0000270-01-02"));
  tm = TM (0, 1, 2, 7, 8, 9);
  CHECK (writes (&tm, "%F", "0-01-02"));
#ifdef __CYGWIN__
  tm = TM (12345, 1, 2, 7, 8, 9);
  CHECK (writes (&tm, "%v", " 2-Jan-12345"));
  tm = TM (2026, 1, 2, 7, 8, 9);
  CHECK (writes (&tm, "%011v %012v", " 2-Jan-2026  2-Jan-02026"));
#endif
}

#ifdef __CYGWIN__
FIX (plus, 10, "the + flag writes a sign if the year may have more digits")
{
  /* These are from the table in POSIX.1-2024.  glibc doesn't have the flag. */
  static const struct { int year; const char *format, *expected; } cases[] = {
    { 1970, "%+4Y", "1970" }, { 270, "%+4Y", "0270" },
    { 12345, "%+4Y", "+12345" }, { 270, "%+5Y", "+0270" },
    { 270, "%+3C%y", "+0270" }, { 12345, "%+5Y", "+12345" },
    { 12345, "%+4C%y", "+12345" }, { 12345, "%06Y", "012345" },
    { 12345, "%04C%y", "012345" }, { 123456, "%08Y", "00123456" },
    { 123456, "%06C%y", "00123456" }, { 123456, "%+8Y", "+0123456" },
    { 123456, "%+6C%y", "+0123456" },
    /* And these aren't. */
    { 27, "%+4Y", "0027" }, { 1970, "%+C", "19" }, { 1970, "%+6G", "+01970" },
    { 1970, "%+10F", "1970-06-15" }, { 1970, "%+11F", "+1970-06-15" },
    { -600, "%+5Y", "-0600" }, { -600, "%+3C", "-06" }
  };
  for (size_t i = 0; i < sizeof cases / sizeof *cases; i++)
    {
      struct tm tm = TM (cases[i].year, 6, 15, 7, 8, 9);
      CHECK (writes (&tm, cases[i].format, cases[i].expected));
    }
}
#endif

FIX (offset, 10, "%z writes the sign of an offset of less than an hour")
{
  static const char *const cases[][2] = {
    { "XXX0:30", "-0030 XXX" }, { "XXX-0:30", "+0030 XXX" },
    { "XXX3:30", "-0330 XXX" }, { "XXX-12:45", "+1245 XXX" },
    { "XXX0:00:30", "-0000 XXX" }, { "UTC0", "+0000 UTC" }
  };
  time_t t = 1000000000;
  for (size_t i = 0; i < sizeof cases / sizeof *cases; i++)
    {
      set_zone (cases[i][0]);
      CHECK (writes (localtime (&t), "%z %Z", cases[i][1]));
    }
}

/* The two threads of zone_race start each round together. */
static pthread_barrier_t barrier;
enum { ROUNDS = 2000 };

static void *
write_offsets (void *arg)
{
  char result[20];
  for (int i = 0; i < ROUNDS; i++)
    {
      pthread_barrier_wait (&barrier);
      strftime (result, sizeof result, "%z", arg);
      pthread_barrier_wait (&barrier);
    }
  return NULL;
}

RARE (zone_race, 30, "localtime() is right while strftime() loads the zone")
{
  time_t t = 1000000000;
  struct tm utc = *gmtime (&t);
  CHECK (pthread_barrier_init (&barrier, NULL, 2) == 0);
  pthread_t thread = start_thread (write_offsets, &utc);
  for (int i = 0; i < ROUNDS; i++)
    {
      /* The other thread doesn't run now. */
      CHECK (setenv ("TZ", i % 2 ? "AAA5" : "BBB-9", 1) == 0);
      pthread_barrier_wait (&barrier);
      struct tm *tm = localtime (&t);
      pthread_barrier_wait (&barrier);
      CHECK (tm->tm_hour == (i % 2 ? 20 : 10) && tm->tm_min == 46);
    }
  CHECK (ends (thread, 10000));
}

/*** Locales with digits of their own ***/

FIX (digits_space, 10, "strftime() writes nothing behind its buffer")
{
  struct tm tm = TM (2026, 12, 15, 11, 30, 45);
  use_locale ("fa_IR.UTF-8");
  CHECK (writes (&tm, "%x", "۲۶/۱۲/۱۵"));
  CHECK (respects_size (&tm, "%x"));
  CHECK (respects_size (&tm, "%Om"));
}

FIX (digits_day, 10, "%Od and %Oe only write the digits of the locale")
{
  struct tm tm = TM (2026, 1, 5, 7, 8, 9);
  use_locale ("fa_IR.UTF-8");
  CHECK (writes (&tm, "%x", "۲۶/۰۱/۰۵"));
  CHECK (writes (&tm, "%Od %Oe", "۰۵ ۰۵"));
  use_locale ("ja_JP.UTF-8");
  CHECK (writes (&tm, "%Od %Oe %Om", "五 五 一"));
  /* This one has no digits of its own. */
  use_locale ("en_US.UTF-8");
  CHECK (writes (&tm, "%Od|%Oe", "05| 5"));
}

FIX (digits_century, 10, "%OC writes digits of the locale, as in Burmese dates")
{
  struct tm tm = TM (2026, 1, 5, 7, 8, 9), before = TM (-600, 1, 5, 7, 8, 9);
  char date[200];
  use_locale ("my_MM.UTF-8");
  CHECK (writes (&tm, "%OC%Oy", "၂၀၂၆"));
  CHECK (strftime (date, sizeof date, "%x", &tm) > 0);
  CHECK (strncmp (date, "၂၀၂၆ ", strlen ("၂၀၂၆ ")) == 0);
  CHECK (writes (&before, "%OC", "-6"));
}

#ifdef __CYGWIN__
FIX (era_leak, 10, "%EY doesn't leak memory for a year before all eras")
{
  struct tm tm = TM (-600, 1, 5, 7, 8, 9);
  use_locale ("th_TH.UTF-8");
  CHECK (writes (&tm, "%EY", "-600"));
  size_t used = mallinfo ().uordblks;
  for (int i = 0; i < 100; i++)
    {
      CHECK (writes (&tm, "%EY", "-600"));
    }
  CHECK (mallinfo ().uordblks - used < 1000);
}
#endif

TEST (eras, 10, "%EC, %Ey and %EY write the era")
{
  struct tm tm = TM (2019, 5, 1, 7, 8, 9);
  use_locale ("ja_JP.UTF-8");
  CHECK (writes (&tm, "%EY", "令和元年"));
  tm = TM (2019, 4, 30, 7, 8, 9);
  CHECK (writes (&tm, "%EC|%Ey|%EY", "平成|31|平成31年"));
}
