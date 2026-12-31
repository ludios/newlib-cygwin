/* scanf.c: sscanf() and fscanf().  See wscanf.c for wide characters. */

#include "test.h"
#include <float.h>
#include <malloc.h>
#include <math.h>
#include <stdarg.h>
#include <wchar.h>

/*** What the format has besides conversions ***/

TEST (literal, 5, "a character that differs from the format isn't the end")
{
  int i;
  CHECK (sscanf ("b=5", "a=%d", &i) == 0);
  CHECK (sscanf ("1,2", "%d;%d", &i, &i) == 1);
  CHECK (sscanf ("", "a=%d", &i) == EOF);
  CHECK (sscanf ("a=5", "a=%d", &i) == 1 && i == 5);
}

FIX (percent, 5, "%% skips white space in the input")
{
  int i, j, n;
  CHECK (sscanf ("5 \n%7", "%d%%%n%d", &i, &n, &j) == 2);
  CHECK (i == 5 && n == 4 && j == 7);
  CHECK (sscanf ("5% 7", "%d%%%d", &i, &j) == 2 && j == 7);
  CHECK (sscanf (" ", "%%%d", &i) == EOF);
  CHECK (sscanf (" 5", "%%%d", &i) == 0);
}

/*** %[ ***/

TEST (set_no_match, 5, "%[ fails if no character matches")
{
  char s[10] = "old";
  int i = 0;
  CHECK (sscanf ("123", "%[abc]%d", s, &i) == 0);
  CHECK (sscanf ("123", "%*[abc]%d", &i) == 0);
  CHECK (sscanf ("1 2", "%d%[abc]", &i, s) == 1);
  CHECK (sscanf ("", "%[abc]", s) == EOF);
  CHECK (strcmp (s, "old") == 0 && i == 1);
}

FIX (wide_set_no_match, 5, "%l[ fails if no character matches")
{
  wchar_t w[10];
  int i = 0;
  CHECK (sscanf ("123", "%l[abc]%d", w, &i) == 0);
  CHECK (sscanf ("1 2", "%d%l[abc]", &i, w) == 1 && i == 1);
  CHECK (sscanf ("", "%l[abc]", w) == EOF);
  CHECK (sscanf ("ab123", "%l[abc]%d", w, &i) == 2);
  CHECK (wcscmp (w, L"ab") == 0 && i == 123);
}

/*** %m ***/

FIX (m_failed, 5, "%m stores NULL if the conversion fails")
{
  char *s = invalid, *t = invalid;
  wchar_t *w = invalid;
  CHECK (sscanf ("123", "%m[abc]", &s) == 0 && s == NULL);
  CHECK (sscanf ("123", "%ml[abc]", &w) == 0 && w == NULL);
  CHECK (sscanf ("ab 12", "%ms %m[ab]", &s, &t) == 1 && t == NULL);
  CHECK (strcmp (s, "ab") == 0);
  free (s);
}

TEST (m_mixed, 5, "%m keeps what it has read if another conversion fails")
{
  char *s, *t;
  wchar_t *w;
  int i;
  CHECK (sscanf ("a bc 12 x", "%ms %mls %m[12] %d", &s, &w, &t, &i) == 3);
  CHECK (strcmp (s, "a") == 0 && wcscmp (w, L"bc") == 0);
  CHECK (strcmp (t, "12") == 0);
  free (s);
  free (t);
  free (w);
}

/*** Widths ***/

/* Read from a pipe that contains "123" and stays open.  Return whether fscanf()
   is content with that. */
static bool __attribute__ ((format (scanf, 1, 2)))
is_enough (const char *format, ...)
{
  int fds[2], result;
  va_list arguments;
  CHECK (pipe (fds) == 0);
  FILE *file = fdopen (fds[0], "r");
  set_nonblocking (fds[0], true);
  CHECK (file && write (fds[1], "123", 3) == 3);
  va_start (arguments, format);
  result = vfscanf (file, format, arguments);
  va_end (arguments);
  bool enough = result != EOF && !ferror (file);
  CHECK (fclose (file) == 0 && close (fds[1]) == 0);
  return enough;
}

TEST (width_reached, 5, "%3s doesn't wait for a fourth character")
{
  char s[10];
  CHECK (is_enough ("%3s", s) && strcmp (s, "123") == 0);
  CHECK (is_enough ("%3[1-3]", s) && strcmp (s, "123") == 0);
  CHECK (is_enough ("%3c", s) && strcmp (s, "123") == 0);
}

/* For %3d, scanf() does wait for one, in glibc, too. */
FIX (float_width_reached, 5, "%3f doesn't wait for a fourth character")
{
  float f;
  CHECK (is_enough ("%3f", &f) && f == 123);
}

FIX (wide_width_reached, 5, "%3ls doesn't wait for a fourth character")
{
  wchar_t w[10] = L"";
  CHECK (is_enough ("%3ls", w) && wcscmp (w, L"123") == 0);
  CHECK (is_enough ("%3l[1-3]", w) && wcscmp (w, L"123") == 0);
  CHECK (is_enough ("%3lc", w) && wcscmp (w, L"123") == 0);
}

TEST (after_width, 5, "the next conversion goes on where a width has ended")
{
  char s[10], c;
  wchar_t w[10];
  int i;
  float f;
  CHECK (sscanf ("1234567-3x", "%2d%2x%3f%2d%c", &i, &i, &f, &i, &c) == 5);
  CHECK (f == 567 && i == -3 && c == 'x');
  CHECK (sscanf ("abcdefghi", "%2s%*2[a-z]%2ls%*2[a-z]%c", s, w, &c) == 3);
  CHECK (strcmp (s, "ab") == 0 && wcscmp (w, L"ef") == 0 && c == 'i');
}

FIX (too_few, 5, "%5c fails if there are only 3 characters")
{
  char s[10];
  wchar_t w[10];
  int i;
  CHECK (sscanf ("abc", "%5c", s) == EOF);
  CHECK (sscanf ("abc", "%5lc", w) == EOF);
  CHECK (sscanf ("1abc", "%d%5c", &i, s) == 1);
  CHECK (sscanf ("1abc", "%d%*5c%n", &i, &i) == 1 && i == 1);
}

TEST (exactly_enough, 5, "%5c reads 5 characters, white space, too")
{
  char s[10] = "";
  wchar_t w[10] = L"";
  int n;
  CHECK (sscanf ("ab\n  ", "%5c%n", s, &n) == 1 && n == 5);
  CHECK (strcmp (s, "ab\n  ") == 0);
  CHECK (sscanf ("ab\n  c", "%5lc%*c%n", w, &n) == 1 && n == 6);
  CHECK (wcscmp (w, L"ab\n  ") == 0);
  CHECK (sscanf ("ab\n  ", "%*5c%n", &n) == 0 && n == 5);
}

/*** Numbers ***/

TEST (integers, 5, "%d, %i, %o, %u, %x and %p store the number")
{
  int i, j, k, l, n;
  unsigned u, v;
  void *p;
  long long ll;
  signed char c;
  short h;
  CHECK (sscanf ("-12 +0034 0 00", "%d%d%d%d%n", &i, &j, &k, &l, &n) == 4);
  CHECK (i == -12 && j == 34 && k == 0 && l == 0 && n == 14);
  CHECK (sscanf ("-0x1f 010 08 9", "%i%i%i%n%i", &i, &j, &k, &n, &l) == 4);
  CHECK (i == -31 && j == 8 && k == 0 && n == 11 && l == 8);
  CHECK (sscanf ("0X00fF 0fg", "%x%x%n", &u, &v, &n) == 2);
  CHECK (u == 255 && v == 15 && n == 9);
  CHECK (sscanf ("00x1", "%x%n", &u, &n) == 1 && u == 0 && n == 2);
  CHECK (sscanf ("0123 4294967295", "%o%u", &u, &v) == 2);
  CHECK (u == 0123 && v == UINT_MAX);
  CHECK (sscanf ("0x100000002", "%p", &p) == 1);
  CHECK (p == (void *) 0x100000002);
  CHECK (sscanf ("-9223372036854775808 -128 -32768", "%lld%hhd%hd", &ll, &c,
		 &h) == 3);
  CHECK (ll == LLONG_MIN && c == -128 && h == SHRT_MIN);
  CHECK (sscanf ("-", "%d", &i) == 0 && sscanf ("x1", "%x", &u) == 0);
  CHECK (sscanf ("+-1", "%d", &i) == 0 && sscanf ("8", "%o", &u) == 0);
  CHECK (sscanf ("12345", "%2d%*2d%i", &i, &j) == 2 && i == 12 && j == 5);
  CHECK (sscanf ("0x123", "%3x%n%i", &u, &n, &i) == 2);
  CHECK (u == 1 && n == 3 && i == 23);
}

FIX (long_integer, 5, "%d reads numbers with any count of digits")
{
  enum { LENGTH = 20000 };
  static char text[LENGTH + 10];
  int n;
  long l;
  unsigned u;
  memset (text, '9', LENGTH);
  strcpy (text + LENGTH, " 7");
  CHECK (sscanf (text, "%ld%n%x", &l, &n, &u) == 2);
  CHECK (l == LONG_MAX && n == LENGTH && u == 7);
  memset (text, '0', LENGTH);
  strcpy (text + LENGTH, "12 7");
  CHECK (sscanf (text, "%ld%n%x", &l, &n, &u) == 2);
  CHECK (l == 12 && n == LENGTH + 2 && u == 7);
  CHECK (sscanf (text, "%li%n%x", &l, &n, &u) == 2);
  CHECK (l == 012 && n == LENGTH + 2 && u == 7);
  CHECK (sscanf (text, "%20001ld%n%x", &l, &n, &u) == 2);
  CHECK (l == 1 && n == LENGTH + 1 && u == 2);
  text[1] = 'x';
  CHECK (sscanf (text, "%li%n%x", &l, &n, &u) == 2);
  CHECK (l == 0x12 && n == LENGTH + 2 && u == 7);
}

TEST (hexadecimal, 5, "%f reads hexadecimal numbers")
{
  double d, e;
  float f;
  int n;
  CHECK (sscanf ("0x1.8p1 -0XAbC.8P-2x", "%la%lf%n", &d, &e, &n) == 2);
  CHECK (d == 3 && e == -687.125 && n == 19);
  CHECK (sscanf ("0x.8 0x00.01p+4 0x1e2", "%lf%lf%f", &d, &e, &f) == 3);
  CHECK (d == .5 && e == .0625 && f == 0x1e2);
  CHECK (sscanf ("0x0p5 -0xfedcp0", "%lf%f", &d, &f) == 2);
  CHECK (d == 0 && f == -0xfedc);
}

FIX (hexadecimal_width, 5, "the 0 before the x counts once for the width")
{
  double d, e, f;
  CHECK (sscanf ("0x1p321", "%6lf%lf", &d, &e) == 2 && d == 0x1p32 && e == 1);
  CHECK (sscanf ("-0x1p321", "%7lf%lf", &d, &e) == 2 && d == -0x1p32);
  CHECK (sscanf ("0x123", "%3lf%1lf%lf", &d, &e, &f) == 3);
  CHECK (d == 1 && e == 2 && f == 3);
}

FIX (hexadecimal_wrong, 5, "0x without digits isn't a number")
{
  double d;
  char s[10];
  CHECK (sscanf ("0x", "%lf", &d) == 0 && sscanf ("0xg", "%lf", &d) == 0);
  CHECK (sscanf ("0x.", "%lf", &d) == 0 && sscanf ("0xp3", "%lf", &d) == 0);
  CHECK (sscanf ("0xnan", "%lf", &d) == 0 && sscanf ("0x1", "%2lf", &d) == 0);

  /* These have no prefix, because it is too late for one. */
  CHECK (sscanf ("0.x5", "%lf%s", &d, s) == 2);
  CHECK (d == 0 && strcmp (s, "x5") == 0);
  CHECK (sscanf ("00x5", "%lf%s", &d, s) == 2);
  CHECK (d == 0 && strcmp (s, "x5") == 0);
  CHECK (sscanf ("1e0x5", "%lf%s", &d, s) == 2);
  CHECK (d == 1 && strcmp (s, "x5") == 0);
}

FIX (huge_exponent, 5, "a tiny number with a huge exponent is 0")
{
  double d;
  CHECK (sscanf ("0.05e-9999999999999999999", "%lf", &d) == 1 && d == 0);
  CHECK (sscanf ("0.05e-9223372036854775807", "%lf", &d) == 1 && d == 0);
  CHECK (sscanf ("0.05e9999999999999999999", "%lf", &d) == 1);
  CHECK (d == INFINITY);
  CHECK (sscanf ("0.05e-000000000000000000001", "%lf", &d) == 1);
  CHECK (d == .005);
}

FIX (negative_zero, 5, "-0 and -nan keep their sign")
{
  static const char *const zeroes[] = {
    "-0", "-0.0", "-.0", "-0.", "-000e5", "-0.00e-5", "-0x0", "-1e-9999" };
  double d;
  float f;
  long double ld;
  for (size_t i = 0; i < sizeof zeroes / sizeof *zeroes; i++)
    {
      CHECK (sscanf (zeroes[i], "%lf", &d) == 1 && d == 0 && signbit (d));
      CHECK (sscanf (zeroes[i], "%f", &f) == 1 && f == 0 && signbit (f));
      CHECK (sscanf (zeroes[i], "%Lf", &ld) == 1 && ld == 0 && signbit (ld));
      CHECK (sscanf (zeroes[i] + 1, "%lf", &d) == 1 && d == 0 && !signbit (d));
    }
  CHECK (sscanf ("-nan", "%f", &f) == 1 && isnan (f) && signbit (f));
  CHECK (sscanf ("nan", "%f", &f) == 1 && isnan (f) && !signbit (f));
}

FIX (float_once, 5, "%f doesn't round to double first")
{
  float f;
  CHECK (sscanf ("1.0000000596046447753906251", "%f", &f) == 1);
  CHECK (f == 0x1.000002p0f);
}

/* Make a text: a beginning, a digit that is repeated 5000 times, and an end. */
static char *
long_text (const char *begin, char digit, const char *end)
{
  static char text[5100];
  char digits[5001] = "";
  memset (digits, digit, 5000);
  snprintf (text, sizeof text, "%s%s%s", begin, digits, end);
  return text;
}

FIX (long_float, 5, "%f reads numbers with any count of digits")
{
  double d, e;
  int n;
  CHECK (sscanf (long_text ("1.", '0', " 9"), "%lf%n%lf", &d, &n, &e) == 2);
  CHECK (d == 1 && n == 5002 && e == 9);
  CHECK (sscanf (long_text ("3.", '3', "e-1 9"), "%lf%lf", &d, &e) == 2);
  CHECK (d == 1. / 3 && e == 9);
  CHECK (sscanf (long_text ("-", '7', ".5e3 9"), "%lf%lf", &d, &e) == 2);
  CHECK (d == -INFINITY && e == 9);
  CHECK (sscanf (long_text ("0x3.", '5', "p-1 9"), "%lf%lf", &d, &e) == 2);
  CHECK (d == 5. / 3 && e == 9);
  CHECK (sscanf (long_text ("0.", '0', "25e4999 9"), "%lf%lf", &d, &e) == 2);
  CHECK (d == .025 && e == 9);
  CHECK (sscanf (long_text ("2e-", '0', "1 9"), "%lf%lf", &d, &e) == 2);
  CHECK (d == .2 && e == 9);
  CHECK (sscanf (long_text ("2e-", '1', " 9"), "%lf%lf", &d, &e) == 2);
  CHECK (d == 0 && e == 9);
  CHECK (sscanf (long_text ("1.", '0', "9"), "%5002lf%lf", &d, &e) == 2);
  CHECK (d == 1 && e == 9);
  CHECK (sscanf (long_text ("1", '0', "e-5000"), "%lf", &d) == 1);
  CHECK (d == 1);
  CHECK (sscanf (long_text ("2", '0', ".5e-05001"), "%lf", &d) == 1);
  CHECK (d == .2);
  CHECK (sscanf (long_text ("0x3", '0', ".fP-20001"), "%lf", &d) == 1);
  CHECK (d == 1.5);
  CHECK (sscanf (long_text ("-1", '0', "e9999999999999999999"), "%lf", &d)
	 == 1);
  CHECK (d == -INFINITY);
}

TEST (float_limits, 5, "%f reads the largest numbers with all digits")
{
  char text[6000];
  double d;
  long double ld;
  snprintf (text, sizeof text, "%.500f", -DBL_MAX);
  CHECK (sscanf (text, "%lf", &d) == 1 && d == -DBL_MAX);
  snprintf (text, sizeof text, "%.1074f", DBL_TRUE_MIN);
  CHECK (sscanf (text, "%lf", &d) == 1 && d == DBL_TRUE_MIN);
  snprintf (text, sizeof text, "%.30Lf", -LDBL_MAX);
  CHECK (sscanf (text, "%Lf", &ld) == 1 && ld == -LDBL_MAX);
}

#ifdef __CYGWIN__
/* In glibc, these aren't numbers at all. */
FIX (no_exponent, 5, "an e without digits isn't a part of the number")
{
  double d, e;
  char s[10];
  CHECK (sscanf ("12.5em 0.05em", "%lfem %lf%s", &d, &e, s) == 3);
  CHECK (d == 12.5 && e == .05 && strcmp (s, "em") == 0);
  CHECK (sscanf ("98765 0.00e+x", "%lf %lf%s", &d, &e, s) == 3);
  CHECK (d == 98765 && e == 0 && strcmp (s, "e+x") == 0);
  CHECK (sscanf ("0x1.8pz", "%lf%s", &d, s) == 2);
  CHECK (d == 1.5 && strcmp (s, "pz") == 0);
  CHECK (sscanf ("0x1.8p-z", "%lf%s", &d, s) == 2);
  CHECK (d == 1.5 && strcmp (s, "p-z") == 0);
}

FIX (infinity_leak, 5, "sscanf() leaks no memory for an unfinished infinity")
{
  double d;
  size_t before = mallinfo ().uordblks;
  for (int i = 0; i < 10; i++)
    CHECK (sscanf ("infinit", "%lf", &d) == 1 && d == INFINITY);
  CHECK (mallinfo ().uordblks == before);
}
#endif
