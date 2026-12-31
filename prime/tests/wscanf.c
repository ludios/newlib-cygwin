/* wscanf.c: swscanf() and fwscanf() */

#include "test.h"
#include <float.h>
#include <locale.h>
#include <math.h>
#include <wchar.h>

/* Our own malloc() etc., which on Cygwin the DLL uses, too.  free() and
   realloc() check that nobody has written beyond the end of the block.  They
   only use the memory of the last block again. */
static _Alignas (16) unsigned char heap[8 << 20];
static size_t used;
enum { MARGIN = 16 };

void *
malloc (size_t size)
{
  unsigned char *block = heap + used + MARGIN;
  if (size > sizeof heap - used - 3 * MARGIN)
    {
      errno = ENOMEM;
      return NULL;
    }
  used += (size + 3 * MARGIN - 1) / MARGIN * MARGIN;
  *(size_t *) (block - MARGIN) = size;
  memset (block + size, '#', MARGIN);
  return block;
}

void
free (void *block)
{
  if (block)
    {
      unsigned char *begin = (unsigned char *) block - MARGIN;
      unsigned char *end = begin + MARGIN + *(size_t *) begin;
      CHECK (memcmp (end, "################", MARGIN) == 0);
      if (heap + used - end < 2 * MARGIN)
	{
	  /* calloc() needs zeros. */
	  memset (begin, 0, heap + used - begin);
	  used = begin - heap;
	}
    }
}

void *
calloc (size_t count, size_t size)
{
  return malloc (count * size);
}

void *
realloc (void *block, size_t size)
{
  void *copy = malloc (size);
  if (copy && block)
    {
      size_t old = *(size_t *) ((unsigned char *) block - MARGIN);
      memcpy (copy, block, old < size ? old : size);
      free (block);
    }
  return copy;
}

/* Open a new file with that text. */
static FILE *
open_text (const char *text)
{
  FILE *file = fopen ("text", "w");
  CHECK (file && fputs (text, file) >= 0 && fclose (file) == 0);
  CHECK ((file = fopen ("text", "r")));
  return file;
}

/*** What the format has besides conversions ***/

FIX (literal, 5, "a character that differs from the format isn't the end")
{
  int i;
  CHECK (swscanf (L"b=5", L"a=%d", &i) == 0);
  CHECK (swscanf (L"1,2", L"%d;%d", &i, &i) == 1);
  CHECK (swscanf (L"", L"a=%d", &i) == EOF);
  CHECK (swscanf (L"a=5", L"a=%d", &i) == 1 && i == 5);
}

FIX (skipped_space, 5, "%n counts white space that the format skips")
{
  int i, j, n;
  CHECK (swscanf (L"1 \n 2 ", L"%d %n%d %n", &i, &n, &j, &j) == 2);
  CHECK (i == 1 && n == 4 && j == 6);
}

FIX (percent, 5, "%% skips white space in the input")
{
  int i, j, n;
  CHECK (swscanf (L"5 \n%7", L"%d%%%n%d", &i, &n, &j) == 2);
  CHECK (i == 5 && n == 4 && j == 7);
  CHECK (swscanf (L"5% 7", L"%d%%%d", &i, &j) == 2 && j == 7);
  CHECK (swscanf (L" ", L"%%%d", &i) == EOF);
  CHECK (swscanf (L" 5", L"%%%d", &i) == 0);
}

/*** %[ ***/

FIX (set_no_match, 5, "%[ fails if no character matches")
{
  char s[10] = "old";
  wchar_t w[10] = L"old";
  int i = 0;
  CHECK (swscanf (L"123", L"%[abc]%d", s, &i) == 0);
  CHECK (swscanf (L"123", L"%l[abc]%d", w, &i) == 0);
  CHECK (swscanf (L"123", L"%*[abc]%d", &i) == 0);
  CHECK (swscanf (L"123", L"%*l[abc]%d", &i) == 0);
  CHECK (swscanf (L"1 2", L"%d%[abc]", &i, s) == 1);
  CHECK (strcmp (s, "old") == 0 && wcscmp (w, L"old") == 0 && i == 1);
}

FIX (set_at_end, 5, "%[ returns EOF at the end")
{
  char s[10] = "old";
  wchar_t w[10] = L"old";
  int i;
  CHECK (swscanf (L"", L"%[abc]", s) == EOF);
  CHECK (swscanf (L"", L"%l[abc]", w) == EOF);
  CHECK (swscanf (L"", L"%*[abc]") == EOF);
  CHECK (swscanf (L"", L"%*l[abc]") == EOF);
  CHECK (swscanf (L"1", L"%d%[abc]", &i, s) == 1 && i == 1);
  CHECK (strcmp (s, "old") == 0 && wcscmp (w, L"old") == 0);
}

FIX (set_unfinished, 5, "a format that ends within a set ends there")
{
  char s[10] = "";
  int n = -1;
  CHECK (swscanf (L"abc", L"%[abc\0]%n", s, &n) == 0 && n == -1);
  CHECK (swscanf (L"abc", L"%[]\0abc]%n", s, &n) == 0 && n == -1);
}

/* Return how many lines fwscanf() reads until it returns EOF. */
static int
count_lines (const char *text, const wchar_t *format)
{
  wchar_t line[100];
  int count = 0;
  FILE *file = open_text (text);
  while (fwscanf (file, format, line) != EOF && count < 100)
    {
      count++;
    }
  CHECK (feof (file));
  fclose (file);
  return count;
}

FIX (lines, 5, "a loop that reads lines with %[ ends with the file")
{
  CHECK (count_lines ("one\ntwo\n", L"%l[^\n]%*c") == 2);
  CHECK (count_lines ("one\ntwo", L"%[^\n]%*c") == 2);
}

/* Return whether a set, e.g. L"%[a-z]%n", matches these and no others of the
   characters. */
static bool
matches (const wchar_t *format, const char *characters, const char *expected)
{
  char found[100], *end = found;
  for (; *characters; characters++)
    {
      wchar_t input[] = { *characters, 0 };
      end += swscanf (input, format, end) == 1 && *end;
    }
  *end = 0;
  return strcmp (found, expected) == 0;
}

FIX (set_range, 5, "%[a-z] matches all letters from a to z")
{
  char s[10];
  int n;
  CHECK (swscanf (L"word-1", L"%[a-z]%n", s, &n) == 1);
  CHECK (strcmp (s, "word") == 0 && n == 4);
  CHECK (matches (L"%[a-c]", "`abcd-", "abc"));
  CHECK (matches (L"%[^a-c]", "`abcd-", "`d-"));
  CHECK (matches (L"%[xa-c0-2]", "x-abcd0123", "xabc012"));
  CHECK (matches (L"%[]-a]", "\\]^`ab-", "]^`a"));
  CHECK (matches (L"%[+--]", "*+,-.", "+,-"));
}

TEST (set_hyphen, 5, "a hyphen at the start or the end of a set is one")
{
  CHECK (matches (L"%[a-]", "ab-", "a-"));
  CHECK (matches (L"%[-c]", "abc-", "c-"));
  CHECK (matches (L"%[^-c]", "abc-", "ab"));
  CHECK (matches (L"%[c-a]", "abc-", "ac-"));
  CHECK (matches (L"%[]a]", "]ab", "]a"));
}

/*** Widths ***/

/* Read from a pipe that contains "abc" and stays open.  Return whether
   fwscanf() is content with that, and converts one string, or stores only the
   number of characters. */
static bool
is_enough (const wchar_t *format, int strings)
{
  union { wchar_t w[10]; int n; } data;
  int fds[2], result;
  CHECK (pipe (fds) == 0);
  FILE *file = fdopen (fds[0], "r");
  set_nonblocking (fds[0], true);
  CHECK (file && write (fds[1], "abc", 3) == 3);
  result = fwscanf (file, format, &data);
  bool enough = result == strings && !ferror (file)
		&& (strings || data.n == 3);
  CHECK (fclose (file) == 0 && close (fds[1]) == 0);
  return enough;
}

FIX (width_reached, 5, "%3s doesn't wait for a fourth character")
{
  CHECK (is_enough (L"%3s", 1));
  CHECK (is_enough (L"%3ls", 1));
  CHECK (is_enough (L"%*3ls%n", 0));
  CHECK (is_enough (L"%3[abc]", 1));
  CHECK (is_enough (L"%3l[abc]", 1));
  CHECK (is_enough (L"%*3l[abc]%n", 0));
}

TEST (after_width, 5, "the next conversion goes on where a width has ended")
{
  char s[10], t[10];
  wchar_t v[10], w[10], c;
  CHECK (swscanf (L"abcdefghi", L"%2s%2[cde]%2ls%2l[^i]%lc", s, t, v, w, &c)
	 == 5);
  CHECK (strcmp (s, "ab") == 0 && strcmp (t, "cd") == 0);
  CHECK (wcscmp (v, L"ef") == 0 && wcscmp (w, L"gh") == 0 && c == L'i');
  CHECK (swscanf (L"abcdefghi", L"%*2s%*2[cde]%*2ls%*2l[^i]%lc", &c) == 1);
  CHECK (c == L'i');
  CHECK (swscanf (L"ab cde", L"%3s%*3l[ abc]%lc", s, &c) == 2);
  CHECK (strcmp (s, "ab") == 0 && c == L'd');
  CHECK (swscanf (L"ab", L"%2s%3ls", s, w) == 1 && strcmp (s, "ab") == 0);
}

FIX (too_few, 5, "%5c fails if there are only 3 characters")
{
  char s[10];
  wchar_t w[10];
  int i;
  CHECK (swscanf (L"abc", L"%5c", s) == EOF);
  CHECK (swscanf (L"abc", L"%5lc", w) == EOF);
  CHECK (swscanf (L"1abc", L"%d%5c", &i, s) == 1);
  CHECK (swscanf (L"1abc", L"%d%*5c%n", &i, &i) == 1 && i == 1);
}

TEST (exactly_enough, 5, "%5c reads 5 characters, white space, too")
{
  char s[10] = "";
  wchar_t w[10] = L"";
  int n;
  CHECK (swscanf (L"ab\n  ", L"%5c%n", s, &n) == 1 && n == 5);
  CHECK (strcmp (s, "ab\n  ") == 0);
  CHECK (swscanf (L"ab\n  c", L"%5lc%*c%n", w, &n) == 1 && n == 6);
  CHECK (wcscmp (w, L"ab\n  ") == 0);
  CHECK (swscanf (L"ab\n  ", L"%*5c%n", &n) == 0 && n == 5);
}

/* U+1F600, which is two wchar_t's on Cygwin */
#define SMILEY L"\U0001F600"

TEST (smiley_width, 5, "a character is one for the width of %s in UTF-8")
{
  char s[10], t[10], u[10];
  wchar_t c;
  CHECK (setlocale (LC_ALL, "C.UTF-8"));
  CHECK (swscanf (SMILEY SMILEY SMILEY L"a", L"%1s%1c%1[^a]%lc", s, t, u, &c)
	 == 4);
  t[4] = 0;
  CHECK (strcmp (s, "\360\237\230\200") == 0);
  CHECK (strcmp (t, s) == 0 && strcmp (u, s) == 0 && c == L'a');
}

#ifdef __CYGWIN__
FIX (smiley_width_gb18030, 5, "a character is one for the width in GB18030")
{
  char s[10], t[10], u[10];
  wchar_t c;
  CHECK (setlocale (LC_ALL, "zh_CN.GB18030"));
  CHECK (swscanf (SMILEY SMILEY SMILEY L"a", L"%1s%1c%1[^a]%lc", s, t, u, &c)
	 == 4);
  t[4] = 0;
  CHECK (strcmp (s, "\224\071\374\066") == 0);
  CHECK (strcmp (t, s) == 0 && strcmp (u, s) == 0 && c == L'a');
}
#endif

/*** %m ***/

/* Read a text of that many characters with %mc, %ms and %m[, and check that it
   is right, and that nothing gets written beyond the end of the block. */
static void
read_allocated (const wchar_t *text, int length)
{
  static const wchar_t *const formats[] = {
    L"%%%dmc", L"%%%dms", L"%%%dm[^!]" };
  char expected[1000];
  size_t size = wcstombs (expected, text, sizeof expected);
  CHECK (size < sizeof expected);
  for (int i = 0; i < 3; i++)
    {
      wchar_t format[20];
      char *s = NULL;
      swprintf (format, 20, formats[i], length);
      CHECK (swscanf (text, format, &s) == 1);
      CHECK (memcmp (s, expected, i == 0 ? size : size + 1) == 0);
      free (s);
    }
}

FIX (m_room, 5, "%mc doesn't write beyond the end of its block")
{
  static const char *const locales[] = {
#ifdef __CYGWIN__
    "ja_JP.SJIS", "zh_CN.GBK", "zh_CN.GB18030",
#endif
    "C.UTF-8" };
  for (size_t i = 0; i < sizeof locales / sizeof *locales; i++)
    {
      CHECK (setlocale (LC_ALL, locales[i]));
      for (int length = 1; length < 100; length++)
	{
	  /* Up to 4 letters, then hiragana */
	  for (int letters = 0; letters < 5 && letters <= length; letters++)
	    {
	      wchar_t text[100] = L"";
	      wmemset (text, L'\x3042', length);
	      wmemset (text, L'a', letters);
	      read_allocated (text, length);
	    }
	}
    }
}

FIX (m_failed, 5, "%m stores NULL if the conversion fails")
{
  char *s = invalid, *t = invalid;
  wchar_t *w = invalid;
  int i;
  CHECK (swscanf (L"123", L"%m[abc]", &s) == 0 && s == NULL);
  CHECK (swscanf (L"123", L"%ml[abc]", &w) == 0 && w == NULL);
  s = invalid, w = invalid;
  CHECK (swscanf (L"5", L"%d%mc", &i, &s) == 1 && s == NULL);
  CHECK (swscanf (L"5", L"%d%mlc", &i, &w) == 1 && w == NULL);
  CHECK (swscanf (L"ab 12", L"%ms %m[ab]", &s, &t) == 1 && t == NULL);
  CHECK (strcmp (s, "ab") == 0);
  free (s);
}

TEST (m_mixed, 5, "%m keeps what it has read if another conversion fails")
{
  char *s[10];
  wchar_t *w;
  int i;
  CHECK (swscanf (L"a bc x", L"%ms %mls %d", &s[0], &w, &i) == 2);
  CHECK (strcmp (s[0], "a") == 0 && wcscmp (w, L"bc") == 0);
  free (s[0]);
  free (w);
  CHECK (swscanf (L"0123456789 ", L"%mc%mc%mc%mc%mc%mc%mc%mc%mc%mc%d", &s[0],
		  &s[1], &s[2], &s[3], &s[4], &s[5], &s[6], &s[7], &s[8],
		  &s[9], &i) == 10);
  for (i = 0; i < 10; i++)
    {
      CHECK (*s[i] == '0' + i);
      free (s[i]);
    }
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
  CHECK (swscanf (L"-12 +0034 0 00", L"%d%d%d%d%n", &i, &j, &k, &l, &n) == 4);
  CHECK (i == -12 && j == 34 && k == 0 && l == 0 && n == 14);
  CHECK (swscanf (L"-0x1f 010 08 9", L"%i%i%i%n%i", &i, &j, &k, &n, &l) == 4);
  CHECK (i == -31 && j == 8 && k == 0 && n == 11 && l == 8);
  CHECK (swscanf (L"0X00fF 0fg", L"%x%x%n", &u, &v, &n) == 2);
  CHECK (u == 255 && v == 15 && n == 9);
  CHECK (swscanf (L"00x1", L"%x%n", &u, &n) == 1 && u == 0 && n == 2);
  CHECK (swscanf (L"0123 4294967295", L"%o%u", &u, &v) == 2);
  CHECK (u == 0123 && v == UINT_MAX);
  CHECK (swscanf (L"0x100000002", L"%p", &p) == 1);
  CHECK (p == (void *) 0x100000002);
  CHECK (swscanf (L"-9223372036854775808 -128 -32768", L"%lld%hhd%hd", &ll, &c,
		 &h) == 3);
  CHECK (ll == LLONG_MIN && c == -128 && h == SHRT_MIN);
  CHECK (swscanf (L"-", L"%d", &i) == 0 && swscanf (L"x1", L"%x", &u) == 0);
  CHECK (swscanf (L"+-1", L"%d", &i) == 0 && swscanf (L"8", L"%o", &u) == 0);
  CHECK (swscanf (L"12345", L"%2d%*2d%i", &i, &j) == 2 && i == 12 && j == 5);
  CHECK (swscanf (L"0x123", L"%3x%n%i", &u, &n, &i) == 2);
  CHECK (u == 1 && n == 3 && i == 23);
}

FIX (long_integer, 5, "%d reads numbers with any count of digits")
{
  enum { LENGTH = 20000 };
  static wchar_t text[LENGTH + 10];
  int n;
  long l;
  unsigned u;
  wmemset (text, L'9', LENGTH);
  wcscpy (text + LENGTH, L" 7");
  CHECK (swscanf (text, L"%ld%n%x", &l, &n, &u) == 2);
  CHECK (l == LONG_MAX && n == LENGTH && u == 7);
  wmemset (text, L'0', LENGTH);
  wcscpy (text + LENGTH, L"12 7");
  CHECK (swscanf (text, L"%ld%n%x", &l, &n, &u) == 2);
  CHECK (l == 12 && n == LENGTH + 2 && u == 7);
  CHECK (swscanf (text, L"%li%n%x", &l, &n, &u) == 2);
  CHECK (l == 012 && n == LENGTH + 2 && u == 7);
  CHECK (swscanf (text, L"%20001ld%n%x", &l, &n, &u) == 2);
  CHECK (l == 1 && n == LENGTH + 1 && u == 2);
  text[1] = L'x';
  CHECK (swscanf (text, L"%li%n%x", &l, &n, &u) == 2);
  CHECK (l == 0x12 && n == LENGTH + 2 && u == 7);
}

FIX (long_double, 5, "%Lf stores the number")
{
  wchar_t text[6000];
  long double a, b;
  CHECK (swscanf (L"-1.5 0.1", L"%Lf%Lg", &a, &b) == 2);
  CHECK (a == -1.5 && b == 0.1L);
  CHECK (swscanf (L"0.05e1 1e4000", L"%Lf%Lf", &a, &b) == 2);
  CHECK (a == 0.5 && b == 1e4000L);
  CHECK (swscanf (L"inf -nan", L"%Lf%Lf", &a, &b) == 2);
  CHECK (isinf (a) && isnan (b));
  swprintf (text, 6000, L"%.30Lf", -LDBL_MAX);
  CHECK (swscanf (text, L"%Lf", &a) == 1 && a == -LDBL_MAX);
}

FIX (infinity, 5, "%f reads infinity in upper and lower case")
{
  double d[4];
  int n;
  CHECK (swscanf (L"INF -Infinity iNfInItY inf", L"%lf%lf%lf%lf%n", &d[0],
		  &d[1], &d[2], &d[3], &n) == 4);
  CHECK (n == 26);
  CHECK (d[0] == INFINITY && d[1] == -INFINITY);
  CHECK (d[2] == INFINITY && d[3] == INFINITY);
}

FIX (hexadecimal, 5, "%f reads hexadecimal numbers")
{
  double d, e;
  float f;
  int n;
  CHECK (swscanf (L"0x1.8p1 -0XAbC.8P-2x", L"%la%lf%n", &d, &e, &n) == 2);
  CHECK (d == 3 && e == -687.125 && n == 19);
  CHECK (swscanf (L"0x.8 0x00.01p+4 0x1e2", L"%lf%lf%f", &d, &e, &f) == 3);
  CHECK (d == .5 && e == .0625 && f == 0x1e2);
  CHECK (swscanf (L"0x0p5 -0xfedcp0", L"%lf%f", &d, &f) == 2);
  CHECK (d == 0 && f == -0xfedc);
}

FIX (hexadecimal_width, 5, "the 0 before the x counts once for the width")
{
  double d, e, f;
  CHECK (swscanf (L"0x1p321", L"%6lf%lf", &d, &e) == 2);
  CHECK (d == 0x1p32 && e == 1);
  CHECK (swscanf (L"-0x1p321", L"%7lf%lf", &d, &e) == 2 && d == -0x1p32);
  CHECK (swscanf (L"0x123", L"%3lf%1lf%lf", &d, &e, &f) == 3);
  CHECK (d == 1 && e == 2 && f == 3);
}

FIX (hexadecimal_wrong, 5, "0x without digits isn't a number")
{
  double d;
  char s[10];
  CHECK (swscanf (L"0x", L"%lf", &d) == 0 && swscanf (L"0xg", L"%lf", &d) == 0);
  CHECK (swscanf (L"0x.", L"%lf", &d) == 0);
  CHECK (swscanf (L"0xp3", L"%lf", &d) == 0);
  CHECK (swscanf (L"0xnan", L"%lf", &d) == 0);
  CHECK (swscanf (L"0x1", L"%2lf", &d) == 0);

  /* These have no prefix, because it is too late for one. */
  CHECK (swscanf (L"0.x5", L"%lf%s", &d, s) == 2);
  CHECK (d == 0 && strcmp (s, "x5") == 0);
  CHECK (swscanf (L"00x5", L"%lf%s", &d, s) == 2);
  CHECK (d == 0 && strcmp (s, "x5") == 0);
  CHECK (swscanf (L"1e0x5", L"%lf%s", &d, s) == 2);
  CHECK (d == 1 && strcmp (s, "x5") == 0);
}

FIX (huge_exponent, 5, "a tiny number with a huge exponent is 0")
{
  double d;
  CHECK (swscanf (L"0.05e-9999999999999999999", L"%lf", &d) == 1 && d == 0);
  CHECK (swscanf (L"0.05e-9223372036854775807", L"%lf", &d) == 1 && d == 0);
  CHECK (swscanf (L"0.05e9999999999999999999", L"%lf", &d) == 1);
  CHECK (d == INFINITY);
  CHECK (swscanf (L"0.05e-000000000000000000001", L"%lf", &d) == 1);
  CHECK (d == .005);
}

FIX (negative_zero, 5, "-0 and -nan keep their sign")
{
  static const wchar_t *const zeroes[] = {
    L"-0", L"-0.0", L"-.0", L"-0.", L"-000e5", L"-0.00e-5", L"-0x0",
    L"-1e-9999" };
  double d;
  float f;
  long double ld;
  for (size_t i = 0; i < sizeof zeroes / sizeof *zeroes; i++)
    {
      CHECK (swscanf (zeroes[i], L"%lf", &d) == 1 && d == 0 && signbit (d));
      CHECK (swscanf (zeroes[i], L"%f", &f) == 1 && f == 0 && signbit (f));
      CHECK (swscanf (zeroes[i], L"%Lf", &ld) == 1 && ld == 0);
      CHECK (signbit (ld));
      CHECK (swscanf (zeroes[i] + 1, L"%lf", &d) == 1 && d == 0);
      CHECK (!signbit (d));
    }
  CHECK (swscanf (L"-nan", L"%f", &f) == 1 && isnan (f) && signbit (f));
  CHECK (swscanf (L"nan", L"%f", &f) == 1 && isnan (f) && !signbit (f));
}

FIX (float_once, 5, "%f doesn't round to double first")
{
  float f;
  CHECK (swscanf (L"1.0000000596046447753906251", L"%f", &f) == 1);
  CHECK (f == 0x1.000002p0f);
}

/* Make a text: a beginning, a digit that is repeated 5000 times, and an end. */
static wchar_t *
long_text (const wchar_t *begin, wchar_t digit, const wchar_t *end)
{
  static wchar_t text[5100];
  wchar_t digits[5001] = L"";
  wmemset (digits, digit, 5000);
  swprintf (text, 5100, L"%ls%ls%ls", begin, digits, end);
  return text;
}

FIX (long_float, 5, "%f reads numbers with any count of digits")
{
  double d, e;
  int n;
  CHECK (swscanf (long_text (L"1.", L'0', L" 9"), L"%lf%n%lf", &d, &n, &e)
	 == 2);
  CHECK (d == 1 && n == 5002 && e == 9);
  CHECK (swscanf (long_text (L"3.", L'3', L"e-1 9"), L"%lf%lf", &d, &e) == 2);
  CHECK (d == 1. / 3 && e == 9);
  CHECK (swscanf (long_text (L"-", L'7', L".5e3 9"), L"%lf%lf", &d, &e) == 2);
  CHECK (d == -INFINITY && e == 9);
  CHECK (swscanf (long_text (L"0x3.", L'5', L"p-1 9"), L"%lf%lf", &d, &e) == 2);
  CHECK (d == 5. / 3 && e == 9);
  CHECK (swscanf (long_text (L"0.", L'0', L"25e4999 9"), L"%lf%lf", &d, &e)
	 == 2);
  CHECK (d == .025 && e == 9);
  CHECK (swscanf (long_text (L"2e-", L'0', L"1 9"), L"%lf%lf", &d, &e) == 2);
  CHECK (d == .2 && e == 9);
  CHECK (swscanf (long_text (L"2e-", L'1', L" 9"), L"%lf%lf", &d, &e) == 2);
  CHECK (d == 0 && e == 9);
  CHECK (swscanf (long_text (L"1.", L'0', L"9"), L"%5002lf%lf", &d, &e) == 2);
  CHECK (d == 1 && e == 9);
  CHECK (swscanf (long_text (L"1", L'0', L"e-5000"), L"%lf", &d) == 1);
  CHECK (d == 1);
  CHECK (swscanf (long_text (L"2", L'0', L".5e-05001"), L"%lf", &d) == 1);
  CHECK (d == .2);
  CHECK (swscanf (long_text (L"0x3", L'0', L".fP-20001"), L"%lf", &d) == 1);
  CHECK (d == 1.5);
  CHECK (swscanf (long_text (L"-1", L'0', L"e9999999999999999999"), L"%lf", &d)
	 == 1);
  CHECK (d == -INFINITY);
}

TEST (float_limits, 5, "%f reads the largest numbers with all digits")
{
  wchar_t text[6000];
  double d;
  swprintf (text, 6000, L"%.500f", -DBL_MAX);
  CHECK (swscanf (text, L"%lf", &d) == 1 && d == -DBL_MAX);
  swprintf (text, 6000, L"%.1074f", DBL_TRUE_MIN);
  CHECK (swscanf (text, L"%lf", &d) == 1 && d == DBL_TRUE_MIN);
}

TEST (floats, 5, "%f, %lf and %g store the number")
{
  float f, g;
  double d, e;
  CHECK (swscanf (L"0.1 -5e-3 +100. .5e2x", L"%f%lf%le%G", &f, &d, &e, &g)
	 == 4);
  CHECK (f == 0.1f && d == -5e-3 && e == 100 && g == 50);
  CHECK (swscanf (L"000.00012345e+2", L"%lf", &d) == 1 && d == .012345);
  CHECK (swscanf (L"inf nan", L"%f%f", &f, &g) == 2);
  CHECK (isinf (f) && isnan (g));
  CHECK (swscanf (L"x", L"%f", &f) == 0 && swscanf (L"+", L"%f", &f) == 0);
  CHECK (swscanf (L".", L"%f", &f) == 0 && swscanf (L"", L"%f", &f) == EOF);
}

#ifdef __CYGWIN__
/* In glibc, these aren't numbers at all. */
FIX (no_exponent, 5, "an e without digits isn't a part of the number")
{
  double d, e;
  char s[10];
  CHECK (swscanf (L"12.5em 0.05em", L"%lfem %lf%s", &d, &e, s) == 3);
  CHECK (d == 12.5 && e == .05 && strcmp (s, "em") == 0);
  CHECK (swscanf (L"98765 0.00e+x", L"%lf %lf%s", &d, &e, s) == 3);
  CHECK (d == 98765 && e == 0 && strcmp (s, "e+x") == 0);
  CHECK (swscanf (L"0x1.8pz", L"%lf%s", &d, s) == 2);
  CHECK (d == 1.5 && strcmp (s, "pz") == 0);
  CHECK (swscanf (L"0x1.8p-z", L"%lf%s", &d, s) == 2);
  CHECK (d == 1.5 && strcmp (s, "p-z") == 0);
}

FIX (incomplete_at_end, 5, "an exponent without digits stays in the input")
{
  double d;
  int i;
  wchar_t w[10];
  CHECK (swscanf (L"1.5e", L"%lf%ls", &d, w) == 2);
  CHECK (d == 1.5 && wcscmp (w, L"e") == 0);
  CHECK (swscanf (L"1.5e+", L"%lf%ls", &d, w) == 2);
  CHECK (d == 1.5 && wcscmp (w, L"e+") == 0);
  CHECK (swscanf (L"0x", L"%x%ls", &i, w) == 2);
  CHECK (i == 0 && wcscmp (w, L"x") == 0);
  CHECK (swscanf (L"1.5e ", L"%lf%ls", &d, w) == 2 && wcscmp (w, L"e") == 0);
}
#endif

/*** Characters that need several bytes ***/

/* Read words from a file with fwscanf(), of which the buffer is that small. */
static void
read_words (int buffer_size)
{
  char buffer[100];
  wchar_t v[10], w[10];
  int i;
  FILE *file = open_text (" \360\237\230\200z 5\360\237\230\200 "
			  "ab\360\237\230\200\342\202\254");
  CHECK (setvbuf (file, buffer, _IOFBF, buffer_size) == 0);
  CHECK (fwscanf (file, L"%ls", w) == 1 && wcscmp (w, SMILEY L"z") == 0);
  CHECK (fwscanf (file, L"%d%ls", &i, w) == 2);
  CHECK (i == 5 && wcscmp (w, SMILEY) == 0);
  CHECK (fwscanf (file, L" %l[ab]%ls", v, w) == 2);
  CHECK (wcscmp (v, L"ab") == 0 && wcscmp (w, SMILEY L"\x20ac") == 0);
  CHECK (fwscanf (file, L"%ls", w) == EOF && !ferror (file));
  CHECK (fclose (file) == 0);
}

FIX (smiley_word, 5, "fwscanf() reads words that begin with a smiley")
{
  CHECK (setlocale (LC_ALL, "C.UTF-8"));
  for (int size = 1; size <= 100; size++)
    {
      read_words (size);
    }
}

FIX (smiley_push_back, 5, "ungetwc() pushes back what fgetwc() has just read")
{
  static const char text[] = "a\360\237\230\200\342\202\254\303\244";
  wchar_t expected[10], c;
  CHECK (setlocale (LC_ALL, "C.UTF-8"));
  CHECK (mbstowcs (expected, text, 10) < 10);
  FILE *file = open_text (text);
  for (int i = 0; expected[i]; i++)
    {
      CHECK ((c = fgetwc (file)) == expected[i]);
      CHECK (ungetwc (c, file) == (wint_t) c && fgetwc (file) == (wint_t) c);
    }
  CHECK (fgetwc (file) == WEOF && feof (file) && !ferror (file));
  CHECK (fclose (file) == 0);
}

#ifdef __CYGWIN__
/* Read and write bytes from 0x80 on in a locale where each is a character. */
static void
check_single_bytes (const char *locale, const char *bytes,
		    const wchar_t *characters)
{
  char again[10] = "";
  wchar_t w[10];
  CHECK (setlocale (LC_ALL, locale));
  FILE *file = open_text (bytes);
  CHECK (fwscanf (file, L" %ls", w) == 1 && wcscmp (w, characters) == 0);
  rewind (file);
  for (int i = 0; characters[i]; i++)
    {
      CHECK (fgetwc (file) == characters[i]);
    }
  CHECK (fgetwc (file) == WEOF && !ferror (file) && fclose (file) == 0);

  file = fopen ("text", "w+");
  for (int i = 0; characters[i]; i++)
    {
      CHECK (fputwc (characters[i], file) == characters[i]);
    }
  CHECK (fclose (file) == 0);
  file = fopen ("text", "r");
  CHECK (fread (again, 1, 9, file) == strlen (bytes) && fclose (file) == 0);
  CHECK (strcmp (again, bytes) == 0);
}

FIX (single_bytes, 5, "fgetwc() and fputwc() convert in single-byte locales")
{
  check_single_bytes ("ru_RU.KOI8-R", "\301\302z", L"\x430\x431z");
  check_single_bytes ("ru_RU.CP1251", "z\340\341", L"z\x430\x431");
  check_single_bytes ("de_DE.ISO-8859-15", "\244\344", L"\x20ac\xe4");

  /* The bytes of these are other characters there. */
  FILE *file = fopen ("text", "w");
  CHECK (setlocale (LC_ALL, "ru_RU.KOI8-R"));
  CHECK (fputwc (L'\xc1', file) == WEOF && ferror (file));
  clearerr (file);
  CHECK (setlocale (LC_ALL, "de_DE.ISO-8859-15"));
  CHECK (fputwc (L'\xa4', file) == WEOF && ferror (file));
}

TEST (latin_1, 5, "fgetwc() and fputwc() work with ISO-8859-1, and in C")
{
  check_single_bytes ("de_DE.ISO-8859-1", "\344z\377", L"\xe4z\xff");
  check_single_bytes ("C", "az", L"az");
  check_single_bytes ("C", "\344z\377", L"\xe4z\xff");
}
#endif
