/* printf.c: printf() and wprintf() */

#include "test.h"
#include <locale.h>
#include <malloc.h>
#include <stdarg.h>
#include <sys/mman.h>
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

/* These follow the number, e.g. in "%1$-8s". */
FIX (numbered_flags, 60, "arguments with numbers can have flags and widths")
{
  CHECK (narrow ("  hello|world   |", "%2$7s|%1$-8s|", "world", "hello"));
  CHECK (wide ("  hello|world   |", "%2$7s|%1$-8ls|", L"world", "hello"));
  CHECK (narrow ("  123456789012 +1.5", "%1$14ld %2$+g", LONG_1, 1.5));
  CHECK (wide ("  123456789012 +1.5", "%1$14ld %2$+g", LONG_1, 1.5));
  CHECK (narrow ("01.50 0x1cbe991a14", "%2$05.2f %1$#lx", LONG_1, 1.5));
  CHECK (wide ("01.50 0x1cbe991a14", "%2$05.2f %1$#lx", LONG_1, 1.5));
}

FIX (numbered_stars, 60, "\"*1$\" takes the width or precision from an argument")
{
  CHECK (narrow ("  1.50 ab   | 1.500", "%4$*1$.*2$f %3$-*5$.2s|%4$*1$.3f",
		 6, 2, "abc", 1.5, 5));
  CHECK (wide ("  1.50 ab   | 1.500", "%4$*1$.*2$f %3$-*5$.2s|%4$*1$.3f",
	       6, 2, "abc", 1.5, 5));
  CHECK (narrow ("123456789012   |", "%1$*2$ld|", LONG_1, -15));
  CHECK (wide ("123456789012   |", "%1$*2$ld|", LONG_1, -15));
}

FIX (numbered_hhn, 60, "arguments with numbers can have the modifier hh")
{
  signed char count[2] = { 0, 77 };
  CHECK (narrow ("abc 5 123456789012", "abc%1$hhn %2$hhd %3$ld", count, 0x105,
		 LONG_1));
  CHECK (count[0] == 3 && count[1] == 77);
  CHECK (wide ("abcd 5 123456789012", "abcd%1$hhn %2$hhd %3$ld", count, 0x105,
	       LONG_1));
  CHECK (count[0] == 4 && count[1] == 77);
}

/* E.g. from a message catalog in another charset */
FIX (numbered_after_invalid, 60, "bytes that aren't a character don't matter")
{
  CHECK (setlocale (LC_ALL, "C.UTF-8"));
  CHECK (narrow ("K\xf6ln: hello, K\xf6ln: world", "K\xf6ln: %1$s, K\xf6ln: %2$s",
		 "hello", "world"));
}

/* Return a copy of the string, with inaccessible memory behind it. */
static char *
at_the_end (const char *string)
{
  size_t page = sysconf (_SC_PAGESIZE), size = strlen (string) + 1;
  char *memory = mmap (NULL, 2 * page, PROT_READ | PROT_WRITE,
		       MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  CHECK (memory != MAP_FAILED);
  CHECK (mprotect (memory + page, page, PROT_NONE) == 0);
  return memcpy (memory + page - size, string, size);
}

/* POSIX doesn't define what this does, but it works with glibc, too. */
FIX (numbered_later, 60, "the first arguments don't need a number")
{
  CHECK (narrow ("a b 1.5 a", "%s %2$s %3$g %1$s", "a", "b", 1.5));
  CHECK (wide ("a b 1.5 a", "%s %2$s %3$g %1$s", "a", "b", 1.5));
}

/* glibc returns -1, and Cygwin the text before that. */
FIX (numbered_unfinished, 60, "a format can end in the middle of a conversion")
{
  snprintf (text, sizeof text, at_the_end ("%1$s %"), "hello");
  snprintf (text, sizeof text, at_the_end ("%1$s %2$-5"), "hello", 1);
}

#ifdef __CYGWIN__
/* glibc has no such limit. */
FIX (numbered_too_large, 60, "printf() fails for 0 and above NL_ARGMAX")
{
  static const char *const formats[] = {
    "%1$s %10$d", "%1$s %1$*10$d", "%1$s %123456$d", "%1$s %1$.*123456$s",
    "%10$d", "%1$s %1$*0$d", "%1$s %1$.*0$d" };
  wchar_t format[100];
  for (size_t i = 0; i < sizeof formats / sizeof *formats; i++)
    {
      errno = 0;
      CHECK (snprintf (text, sizeof text, formats[i], "a", 2) == -1);
      CHECK (errno == EINVAL);
      errno = 0;
      mbstowcs (format, formats[i], 100);
      CHECK (swprintf (wide_text, 500, format, "a", 2) == -1);
      CHECK (errno == EINVAL);
    }
}
#endif

#ifdef __CYGWIN__
/* glibc doesn't leak, but mallinfo() is deprecated there. */
FIX (asprintf_error, 60, "asprintf() doesn't leak memory if it fails")
{
  size_t before = mallinfo ().uordblks;
  char *string;
  for (int i = 0; i < 1000; i++)
    {
      CHECK (asprintf (&string, "%s%ls", "a", L"\u20ac") == -1);
    }
  CHECK (mallinfo ().uordblks < before + 10000);
}
#endif

/*** Streams ***/

/* Return a stream that writes to the file "file", and has this kind of buffer:
   _IONBF as stderr, _IOLBF, or _IOFBF */
static FILE *
open_stream (int buffer)
{
  FILE *stream = fopen ("file", "w");
  CHECK (stream && setvbuf (stream, NULL, buffer, 1024) == 0);
  return stream;
}

/* Close the stream, and return whether the file contains this. */
static bool
wrote (FILE *stream, const char *expected)
{
  char data[500] = "";
  CHECK (fclose (stream) == 0);
  int fd = open ("file", O_RDONLY);
  CHECK (read (fd, data, sizeof data - 1) >= 0 && close (fd) == 0);
  return strcmp (data, expected) == 0;
}

FIX (after_error, 60, "after an error, a stream goes on working")
{
  FILE *stream = open_stream (_IONBF);
  int file = dup (fileno (stream));
  CHECK (dup2 (open ("/dev/full", O_WRONLY), fileno (stream)) >= 0);
  CHECK (fprintf (stream, "%s\n", "lost") == -1 && errno == ENOSPC);
  CHECK (dup2 (file, fileno (stream)) >= 0);
  CHECK (fprintf (stream, "%s\n", "hello") == 6 && ferror (stream));
  CHECK (wrote (stream, "hello\n"));

  CHECK (setlocale (LC_ALL, "C.UTF-8"));
  stream = open_stream (_IONBF);
  CHECK (fwprintf (stream, L"%s\n", "K\xf6ln") == -1 && errno == EILSEQ);
  CHECK (fwprintf (stream, L"%s\n", "hello") == 6);
  CHECK (wrote (stream, "hello\n"));
}

enum { MORE_THAN_A_PIPE = 200000 };

static void *
fill_narrow (void *stream)
{
  CHECK (fprintf (stream, "%*d", MORE_THAN_A_PIPE, 1) == MORE_THAN_A_PIPE);
  return NULL;
}

static void *
fill_wide (void *stream)
{
  CHECK (fwprintf (stream, L"%*d", MORE_THAN_A_PIPE, 1) == MORE_THAN_A_PIPE);
  return NULL;
}

/* Otherwise, other threads can write into the middle of the text. */
FIX (locked, 60, "an unbuffered stream is locked until all is written")
{
  void *(*const functions[]) (void *) = { fill_narrow, fill_wide };
  for (int i = 0; i < 2; i++)
    {
      int fds[2], count = 0;
      char data[1000];
      CHECK (pipe (fds) == 0);
      FILE *stream = fdopen (fds[1], "w");
      CHECK (stream && setvbuf (stream, NULL, _IONBF, 0) == 0);
      pthread_t thread = start_thread (functions[i], stream);
      while (writable (fds[1], 0))
	{
	  sleep_ms (1);
	}
      CHECK (ftrylockfile (stream) != 0);
      while (count < MORE_THAN_A_PIPE)
	{
	  int length = read (fds[0], data, sizeof data);
	  CHECK (length > 0);
	  count += length;
	}
      CHECK (ends (thread, 10000));
      CHECK (ftrylockfile (stream) == 0);
    }
}

#ifdef __CYGWIN__
/* Leave something on the stack. */
static void __attribute__ ((noinline))
use_stack (void)
{
  volatile char garbage[10000];
  for (size_t i = 0; i < sizeof garbage; i++)
    {
      garbage[i] = 0x55;
    }
}

/* On Linux, there are no surrogate pairs. */
FIX (surrogate_pair, 60, "an unbuffered stream remembers half of a character")
{
  CHECK (setlocale (LC_ALL, "C.UTF-8"));
  FILE *stream = open_stream (_IONBF);
  CHECK (fwprintf (stream, L"%lc", 0xd83d) == 1);
  use_stack ();
  CHECK (fwprintf (stream, L"%lc", 0xde00) == 1);
  CHECK (wrote (stream, "\xf0\x9f\x98\x80"));
}

FIX (conversion_state, 60, "converting to GB18030 doesn't depend on old data")
{
  CHECK (setlocale (LC_ALL, "zh_CN.GB18030"));
  FILE *stream = open_stream (_IONBF);
  use_stack ();
  CHECK (fwprintf (stream, L"hello \u4f60") == 7);
  CHECK (wrote (stream, "hello \xc4\xe3"));
}
#endif

/*** Errors ***/

FIX (invalid_string, 60, "swprintf() fails with EILSEQ if a string is invalid")
{
  CHECK (setlocale (LC_ALL, "C.UTF-8"));
  CHECK (swprintf (wide_text, 500, L"%s", "K\xf6ln") == -1 && errno == EILSEQ);
  CHECK (!wide ("", "%s", "K\xf6ln") && errno == EILSEQ);
}

FIX (incomplete_string, 60, "a string can't end in the middle of a character")
{
  static const char *const strings[] = {
    "\xc3", "\xe2\x82", "\xf0\x9f\x98", "hello \xf0\x9f\x98" };
  CHECK (setlocale (LC_ALL, "C.UTF-8"));
  FILE *stream = open_stream (_IOFBF);
  for (size_t i = 0; i < sizeof strings / sizeof *strings; i++)
    {
      errno = 0;
      CHECK (swprintf (wide_text, 500, L"%s", strings[i]) == -1);
      CHECK (errno == EILSEQ);
      errno = 0;
      CHECK (fwprintf (stream, L"%.20s", strings[i]) == -1);
      CHECK (errno == EILSEQ);
    }
  /* The precision can end it before that. */
  CHECK (wide ("hello ", "%.6s", strings[3]));
}

#ifdef __CYGWIN__
/* glibc prints WEOF as a character. */
FIX (invalid_char, 60, "%c sets errno for invalid bytes, and knows 0xff")
{
  CHECK (setlocale (LC_ALL, "C.UTF-8"));
  CHECK (swprintf (wide_text, 500, L"%c", 0xf6) == -1 && errno == EILSEQ);
  CHECK (setlocale (LC_ALL, "en_US.ISO-8859-1"));
  CHECK (swprintf (wide_text, 500, L"%c%c", '\xf6', '\xff') == 2);
  CHECK (wcscmp (wide_text, L"\u00f6\u00ff") == 0);
}
#endif

TEST (too_long, 60, "swprintf() fails if the text doesn't fit")
{
  CHECK (swprintf (wide_text, 6, L"%s", "hello") == 5);
  CHECK (swprintf (wide_text, 5, L"%s", "hello") == -1);
  CHECK (wcsncmp (wide_text, L"hell", 5) == 0);
  CHECK (swprintf (wide_text, 0, L"") == -1);
#ifdef __CYGWIN__
  /* POSIX requires that.  In glibc, it's E2BIG. */
  CHECK (swprintf (wide_text, 5, L"%s", "hello") == -1 && errno == EOVERFLOW);
#endif
}

/* Return whether both functions fail because an int can't hold the length. */
static bool
overflows (const char *format, ...)
{
  va_list ap;
  va_start (ap, format);
  int length = print_narrow (format, ap);
  va_end (ap);
  if (length != -1 || errno != EOVERFLOW)
    {
      return false;
    }
  va_start (ap, format);
  length = print_wide (format, ap);
  va_end (ap);
  /* glibc uses E2BIG for all texts that don't fit. */
  return length == -1 && (errno == EOVERFLOW || errno == E2BIG);
}

FIX (overflow_width, 60, "printf() fails if a width or precision is too large")
{
  CHECK (overflows ("%4294967301d", 1));
  CHECK (overflows ("%2147483648d", 1));
  CHECK (overflows ("%.4294967301s", "hello"));
  CHECK (overflows ("%*d", INT_MIN, 1));
  CHECK (overflows ("%4294967297$d", 1));
}

FIX (overflow_length, 60, "printf() fails if the text is longer than INT_MAX")
{
  CHECK (overflows ("x%2147483647d", 1));
  CHECK (overflows ("%.10d%2147483640s", 1, ""));
  CHECK (overflows ("%.*d", INT_MAX, -1));
}

FIX (overflow_float, 60, "printf() fails if it can't store all digits")
{
  CHECK (overflows ("%.*a", INT_MAX, 1.0));
#ifdef __CYGWIN__
  /* It's the same with glibc, but takes 5 seconds for each number. */
  CHECK (overflows ("%.*f", INT_MAX, 1.0));
  CHECK (overflows ("%.*f", INT_MAX - 10, 1e300));
  CHECK (overflows ("%.*e", INT_MAX, 1.0));
  CHECK (overflows ("%#.*g", INT_MAX, 1.0));
#endif
}

#ifdef __CYGWIN__
/* It's the same with glibc, but takes long, too. */
FIX (huge_precision, 5, "%g with a huge precision needs no huge buffer")
{
  char expected[2000];
  double tiny = __DBL_DENORM_MIN__;
  CHECK (snprintf (expected, sizeof expected, "%.1500g", tiny) == 757);
  CHECK (snprintf (text, sizeof text, "%.*g", INT_MAX, tiny) == 757);
  CHECK (strncmp (text, expected, sizeof text - 1) == 0);
  CHECK (narrow ("1 1e+20", "%.*g %.*Lg", INT_MAX, 1.0, 20, 1e20L));
  CHECK (wide ("0.5", "%.*g", INT_MAX, 0.5));
}
#endif

/* The byte in ISO-8859-1 sets errno to EILSEQ. */
FIX (error_text, 60, "\"%m\" is the error from before the call")
{
  CHECK (setlocale (LC_ALL, "C.UTF-8"));
  errno = ENOENT;
  CHECK (narrow ("K\xf6ln: No such file or directory", "K\xf6ln: %m"));
  errno = ENOENT;
  CHECK (wide ("K\u00f6ln: No such file or directory", "K\u00f6ln: %m"));
}

/*** Strings ***/

TEST (precision, 60, "a string can have a precision")
{
  static const char string[3] = { 'a', 'b', 'c' }; /* no NUL */
  static const wchar_t wide_string[3] = { 'a', 'b', 'c' };
  CHECK (setlocale (LC_ALL, "C.UTF-8"));
  CHECK (narrow ("ab abc  ab", "%.2s %.3s %3.2ls", string, string, wide_string));
  CHECK (wide ("ab abc  ab", "%.2s %.3s %3.2ls", string, string, wide_string));
  CHECK (narrow ("abc", "%.*s", INT_MAX, "abc"));
  CHECK (wide ("abc", "%.*s", INT_MAX, "abc"));
  /* printf() counts bytes, and wprintf() characters. */
  CHECK (narrow ("h\u00e9 h", "%.3s %.2ls", "h\u00e9llo", L"h\u00e9llo"));
  CHECK (wide ("h\u00e9l h\u00e9l", "%.3s %.3ls", "h\u00e9llo", L"h\u00e9llo"));
}

#ifdef __CYGWIN__
/* 1, 2 and 4 bytes, and "!" */
#define GB18030_STRING "a\xc4\xe3\x94\x39\xfc\x36!"
#define GB18030_WIDE L"a\u4f60\xd83d\xde00!"

FIX (gb18030, 60, "strings in GB18030 can contain surrogate pairs")
{
  CHECK (setlocale (LC_ALL, "zh_CN.GB18030"));
  CHECK (swprintf (wide_text, 500, L"%s", GB18030_STRING) == 5);
  CHECK (wcscmp (wide_text, GB18030_WIDE) == 0);
  CHECK (swprintf (wide_text, 500, L"%.7s", GB18030_STRING) == 5);
  CHECK (wcscmp (wide_text, GB18030_WIDE) == 0);
  CHECK (swprintf (wide_text, 500, L"%.2s", GB18030_STRING) == 2);
  CHECK (wcscmp (wide_text, L"a\u4f60") == 0);
  CHECK (mbstowcs (NULL, GB18030_STRING, 0) == 5);
  CHECK (mblen (GB18030_STRING + 3, MB_CUR_MAX) > 0);
}

FIX (gb18030_end, 60, "converting from GB18030 doesn't read behind the string")
{
  static const char *const strings[] = { "a", "abc", "\xc4\xe3", "" };
  CHECK (setlocale (LC_ALL, "zh_CN.GB18030"));
  for (size_t i = 0; i < sizeof strings / sizeof *strings; i++)
    {
      int length = mbstowcs (NULL, strings[i], 0);
      CHECK (length >= 0);
      CHECK (swprintf (wide_text, 500, L"%.9s", at_the_end (strings[i]))
	     == length);
    }
}

/* Convert the string to wide characters, with that many bytes in each call,
   and compare the result. */
static bool
converts (const char *string, size_t size, const wchar_t *expected)
{
  mbstate_t state = { };
  const char *end = string + strlen (string);
  while (string < end)
    {
      wchar_t c;
      size_t rest = end - string, n = size < rest ? size : rest;
      size_t length = mbrtowc (&c, string, n, &state);
      CHECK (length != (size_t) -1 && length != 0);
      string += length == (size_t) -2 ? n : length;
      if (length != (size_t) -2 && c != *expected++)
	{
	  return false;
	}
    }
  return mbsinit (&state) && *expected == 0;
}

TEST (gb18030_pieces, 60, "characters in GB18030 can come in pieces")
{
  char string[MB_LEN_MAX + 1];
  wchar_t expected[3] = L"";
  CHECK (setlocale (LC_ALL, "zh_CN.GB18030"));
  for (int c = 1; c < 0x10000; c++)
    {
      expected[0] = c;
      if (wcstombs (string, expected, sizeof string) != (size_t) -1)
	{
	  for (int size = 1; size <= 4; size++)
	    {
	      CHECK (converts (string, size, expected));
	    }
	}
    }
  /* mbrtowc() can't return both halves of a pair for the last byte alone. */
  CHECK (converts (GB18030_STRING, 2, GB18030_WIDE));
  CHECK (converts (GB18030_STRING, 4, GB18030_WIDE));
  CHECK (converts (GB18030_STRING, 10, GB18030_WIDE));
  mbstate_t state = { };
  CHECK (mbrtowc (expected, "\xff", 1, &state) == (size_t) -1);
  CHECK (mbrtowc (expected, "\x81\x30\x20", 3, &state) == (size_t) -1);
  CHECK (mbrtowc (expected, "\x81\x30\x81\x41", 4, &state) == (size_t) -1);
  CHECK (mbrtowc (expected, "\x81\x7f", 2, &state) == (size_t) -1);
  CHECK (mbrtowc (expected, "\x81", 2, &state) == (size_t) -1);
  CHECK (mbrtowc (expected, "", 1, &state) == 0);
}
#endif

/*** Numbers ***/

#ifdef __CYGWIN__
/* On Linux, a character can't be split into two wide ones. */
FIX (hidden_state, 60, "wprintf() doesn't use the hidden state of mbsrtowcs()")
{
  const char *string = "\xf0\x9f\x98\x80!";
  wchar_t c;
  CHECK (setlocale (LC_ALL, "C.UTF-8"));
  CHECK (mbsrtowcs (&c, &string, 1, NULL) == 1 && c == 0xd83d);
  CHECK (wide ("123.25 1.5e+10", "%.2f %Lg", 123.25, 1.5e10L));
  CHECK (mbsrtowcs (&c, &string, 1, NULL) == 1 && c == 0xde00);
}
#endif

/* Without this locale, there is nothing to test. */
static void
use_separators (void)
{
  if (!setlocale (LC_ALL, "en_US.UTF-8"))
    {
      SKIP ("the locale en_US.UTF-8 doesn't exist");
    }
}

TEST (separators, 60, "\"%'d\" separates the thousands")
{
  use_separators ();
  CHECK (narrow ("1,234,567 -123 1,234.5 00001,234", "%'d %'d %'.1f %'09d",
		 1234567, -123, 1234.5, 1234));
  CHECK (wide ("1,234,567 -123 1,234.5 00001,234", "%'d %'d %'.1f %'09d",
	       1234567, -123, 1234.5, 1234));
}

FIX (separators_precision, 60, "separators don't count for the precision")
{
  use_separators ();
  CHECK (narrow ("0001,234,567 -001,234   01,234", "%'.10d %'.6d %'8.5u",
		 1234567, -1234, 1234));
  CHECK (wide ("0001,234,567 -001,234   01,234", "%'.10d %'.6d %'8.5u",
	       1234567, -1234, 1234));
  CHECK (narrow ("123 1,234,567", "%'.2d %'.7d", 123, 1234567));
  CHECK (wide ("123 1,234,567", "%'.2d %'.7d", 123, 1234567));
}
