/* printf.c: printf() and wprintf() */

#include "test.h"
#include <locale.h>
#include <stdarg.h>
#include <wchar.h>

/* The last result of printf() and of wprintf() */
static char text[500];
static wchar_t wide_text[500];

static int
print_narrow (const char *format, va_list ap)
{
  return vsnprintf (text, sizeof text, format, ap);
}

/* The format is made of bytes, so that most tests can use it for both. */
static int
print_wide (const char *format, va_list ap)
{
  wchar_t wide_format[100];
  CHECK (mbstowcs (wide_format, format, 100) < 100);
  return vswprintf (wide_text, 500, wide_format, ap);
}

/* Return whether printf() makes this text of a format and its arguments. */
static bool
narrow (const char *expected, const char *format, ...)
{
  va_list ap;
  va_start (ap, format);
  int length = print_narrow (format, ap);
  va_end (ap);
  return length == (int) strlen (expected) && strcmp (text, expected) == 0;
}

/* The same for wprintf() */
static bool
wide (const char *expected, const char *format, ...)
{
  wchar_t wide_expected[500];
  int expected_length = mbstowcs (wide_expected, expected, 500);
  va_list ap;
  va_start (ap, format);
  int length = print_wide (format, ap);
  va_end (ap);
  return length == expected_length && wcscmp (wide_text, wide_expected) == 0;
}

/*** Numbered arguments ***/

/* All 64 bits of these matter. */
#define LONG_1 123456789012
#define LONG_2 -210987654321

TEST (numbered, 60, "arguments with numbers can have any type and order")
{
  CHECK (narrow ("world hello", "%2$s %1$s", "hello", "world"));
  CHECK (narrow ("-210987654321 1.5 123456789012", "%2$ld %3$g %1$ld",
		 LONG_1, LONG_2, 1.5));
}

FIX (wide_numbered, 60, "wprintf() knows the types of numbered arguments")
{
  CHECK (wide ("world hello", "%2$s %1$ls", L"hello", "world"));
  CHECK (wide ("-210987654321 1.5 123456789012", "%2$ld %3$g %1$ld",
	       LONG_1, LONG_2, 1.5));
  CHECK (wide ("1.25 2.5", "%2$Lg %1$g", 2.5, 1.25L));
}
