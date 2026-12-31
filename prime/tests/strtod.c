/* strtod.c: strtod(), strtof(), strtold() and their wide-character variants */

#include "test.h"
#include <fenv.h>
#include <float.h>
#include <locale.h>
#include <math.h>
#include <wchar.h>

/*** Hexadecimal numbers ***/

FIX (hex_round, 5, "hexadecimal numbers are rounded to the nearest one")
{
  CHECK (strtod ("0x1.00000000000008p0", NULL) == 1);
  CHECK (strtod ("0x1.0000000000000cp0", NULL) == 0x1.0000000000001p0);
  CHECK (strtod ("0x1.00000000000014p0", NULL) == 0x1.0000000000001p0);
  CHECK (strtod ("0x1.00000000000018p0", NULL) == 0x1.0000000000002p0);
  CHECK (strtold ("0x8000000000000000.8", NULL) == 0x8000000000000000p0L);
  CHECK (strtold ("0x8000000000000000.c", NULL) == 0x8000000000000001p0L);
}

FIX (hex_round_to_smallest, 5,
     "hexadecimal numbers above half the smallest number aren't 0")
{
  CHECK (strtod ("0x1p-1075", NULL) == 0);
  CHECK (strtod ("0x1.00000000000001p-1075", NULL) == 0x1p-1074);
  CHECK (strtold ("0x1p-16446", NULL) == 0);
  CHECK (strtold ("0x1.00000000000000001p-16446", NULL) == 0x1p-16445L);
}

FIX (hex_huge_exponent, 5, "huge exponents of hexadecimal numbers don't wrap")
{
  static const char *const exponents[]
    = { "99999", "2147483648", "3000000000", "4294967296", "4294967297",
	"18446744073709551616", "100000000000000000000000000000" };
  for (size_t i = 0; i < sizeof exponents / sizeof *exponents; i++)
    {
      char big[80], small[80], *end;
      snprintf (big, sizeof big, "0x1p%s", exponents[i]);
      snprintf (small, sizeof small, "0x1p-%s", exponents[i]);
      CHECK (strtod (big, &end) == INFINITY && *end == '\0');
      CHECK (strtold (big, NULL) == INFINITY);
      CHECK (strtod (small, &end) == 0 && *end == '\0');
      CHECK (strtold (small, NULL) == 0);
    }
}

FIX (hex_no_digits, 5, "\"0x\" without digits is the number 0, then an x")
{
  static const char *const texts[] = { "0xg", "0x", "0x.", "0x.g", "0xp1" };
  char *end;
  for (size_t i = 0; i < sizeof texts / sizeof *texts; i++)
    {
      CHECK (strtod (texts[i], &end) == 0 && end == texts[i] + 1);
      CHECK (strtold (texts[i], &end) == 0 && end == texts[i] + 1);
    }
  CHECK (signbit (strtod ("-0xg", &end)) && *end == 'x');
  CHECK (signbit (strtold ("-0xg", &end)) && *end == 'x');
}

FIX (hex_errno, 5, "hexadecimal numbers that are too big or small set errno")
{
  static const struct
  {
    const char *text;
    double value;
    int error;
  } doubles[] = { { "0x1p1024", INFINITY, ERANGE },
		  { "-0x1p99999999999", -INFINITY, ERANGE },
		  { "0x1.fffffffffffff8p1023", INFINITY, ERANGE },
		  { "0x1p-1076", 0, ERANGE },
		  { "0x1p-99999999999", 0, ERANGE },
		  { "0x1.8p-1075", 0x1p-1074, ERANGE },
		  { "0x1.00000000000001p-1070", 0x1p-1070, ERANGE },
		  { "0x1p-1070", 0x1p-1070, 0 }, { "0x1p-1074", 0x1p-1074, 0 },
		  { "0x1p-1022", DBL_MIN, 0 },
		  { "0x1.fffffffffffffp1023", DBL_MAX, 0 }, { "0x0", 0, 0 } };
  static const struct
  {
    const char *text;
    long double value;
    int error;
  } longs[] = { { "0x1p16384", INFINITY, ERANGE }, { "0x1p-16447", 0, ERANGE },
		{ "0x1.8p-16446", 0x1p-16445L, ERANGE },
		{ "0x1.00000000000001p-16440", 0x1p-16440L, ERANGE },
		{ "0x1p-16440", 0x1p-16440L, 0 },
		{ "0x1p-16382", LDBL_MIN, 0 },
		{ "0x1.fffffffffffffffep16383", LDBL_MAX, 0 } };
  for (size_t i = 0; i < sizeof doubles / sizeof *doubles; i++)
    {
      errno = 0;
      CHECK (strtod (doubles[i].text, NULL) == doubles[i].value);
      CHECK (errno == doubles[i].error);
    }
  for (size_t i = 0; i < sizeof longs / sizeof *longs; i++)
    {
      errno = 0;
      CHECK (strtold (longs[i].text, NULL) == longs[i].value);
      CHECK (errno == longs[i].error);
    }
}

TEST (hex_syntax, 5, "hexadecimal numbers end where they should")
{
  static const struct
  {
    const char *text;
    double value;
    const char *rest;
  } tests[] = { { "0x1", 1, "" }, { "0X1P4", 16, "" }, { "0x.8", .5, "" },
		{ "0x1.", 1, "" }, { "0x0", 0, "" }, { "0x0.", 0, "" },
		{ "0x.0p1", 0, "" }, { "0x00.10p+4z", 1, "z" },
		{ "0xap-1", 5, "" }, { "0x1.8.8", 1.5, ".8" },
		{ "0x1p", 1, "p" }, { "0x1p+", 1, "p+" }, { "0x1pa", 1, "pa" },
		{ " \t+0x1fg", 31, "g" } };
  for (size_t i = 0; i < sizeof tests / sizeof *tests; i++)
    {
      char *end;
      CHECK (strtod (tests[i].text, &end) == tests[i].value);
      CHECK (strcmp (end, tests[i].rest) == 0);
      CHECK (strtold (tests[i].text, &end) == tests[i].value);
      CHECK (strcmp (end, tests[i].rest) == 0);
    }
}

/*** What is a number ***/

FIX (no_number, 5, "text that isn't a number gives 0, not -0")
{
  static const char *const texts[] = { "", " ", "-", " -", "+", "-.", "-e5",
				       "-abc", "-.e1", "- 1", "--1", "-i",
				       "-na", "-.inf", "-\t1", ".-1" };
  for (size_t i = 0; i < sizeof texts / sizeof *texts; i++)
    {
      char *end;
      errno = 0;
      double value = strtod (texts[i], &end);
      CHECK (value == 0 && !signbit (value) && end == texts[i]);
      float value_f = strtof (texts[i], &end);
      CHECK (value_f == 0 && !signbit (value_f) && end == texts[i]);
      long double value_l = strtold (texts[i], &end);
      CHECK (value_l == 0 && !signbit (value_l) && end == texts[i]);
      CHECK (errno == 0);
    }
}

FIX (nan_is_quiet, 5, "\"nan(...)\" always gives a quiet NaN")
{
  static const char *const texts[]
    = { "nan", "nan()", "nan(1)", "nan(8000000000000000)", "-NaN(123)",
	"nan(7fffffffffffffff)", "nan(0)", "nan(ffffffffffffffffffff)" };
  for (size_t i = 0; i < sizeof texts / sizeof *texts; i++)
    {
      char *end;
      volatile double value = strtod (texts[i], &end);
      CHECK (*end == '\0' && isnan (value));
      CHECK (!signbit (value) == (texts[i][0] != '-'));
      volatile long double value_l = strtold (texts[i], &end);
      CHECK (*end == '\0' && isnan (value_l));
      CHECK (!signbit (value_l) == (texts[i][0] != '-'));
      /* A signaling one would raise FE_INVALID. */
      CHECK (feclearexcept (FE_ALL_EXCEPT) == 0);
      value += 1;
      value_l += 1;
      CHECK (isnan (value) && isnan (value_l));
      CHECK (!fetestexcept (FE_INVALID));
    }
}

FIX (nan_text, 5, "\"nan(...)\" can contain letters, digits and underscores")
{
  static const struct
  {
    const char *text, *rest;
  } tests[] = { { "-nan(ind)", "" }, { "nan(0x123)", "" }, { "nan(_)", "" },
		{ "NAN(a_Z09z)x", "x" }, { "nan(12zz)", "" }, { "nan()", "" },
		{ "nan(ind", "(ind" }, { "nan(i-d)", "(i-d)" },
		{ "nan(12", "(12" }, { "nan(", "(" }, { "nan(-1)", "(-1)" },
		{ "nan(1 2)", "(1 2)" }, { "nan( )", "( )" },
		{ "nan)", ")" }, { "nano", "o" } };
  for (size_t i = 0; i < sizeof tests / sizeof *tests; i++)
    {
      char *end;
      CHECK (isnan (strtod (tests[i].text, &end)));
      CHECK (strcmp (end, tests[i].rest) == 0);
      CHECK (isnan (strtold (tests[i].text, &end)));
      CHECK (strcmp (end, tests[i].rest) == 0);
    }
}

/*** Decimal numbers ***/

FIX (many_digits, 5, "numbers with many digits just below DBL_MIN are precise")
{
  CHECK (strtod ("169838581027578018454e-328", NULL)
	 == 0xc.3673e746e4cdp-1026);
  CHECK (strtod ("-17558156761186480484336486e-333", NULL)
	 == -0xc.a02bfbff6f3fp-1026);
  CHECK (strtod ("155075109110411626984365330203135581500e-346", NULL)
	 == 0xb.26ae61d8d4e5p-1026);
}

/* Print the numbers just below many powers of 2 with so many digits, and return
   whether strtold() returns them again. */
static bool
survive_below_powers_of_2 (int digits)
{
  for (int i = -16380; i <= 16384; i += 53)
    {
      char text[100];
      long double value = ldexpl (0x1.fffffffffffffffep-1L, i);
      snprintf (text, sizeof text, "%.*Le", digits - 1, value);
      if (strtold (text, NULL) != value)
	{
	  fprintf (stderr, "        %s became %.*Le\n", text, digits - 1,
		   strtold (text, NULL));
	  return false;
	}
    }
  return true;
}

FIX (many_digits_below_power_of_2, 10,
     "numbers with 40 digits just below a power of 2 are right")
{
  CHECK (strtold ("9.75546421973747572253864656807144583e+142", NULL)
	 == 0xf.fffffffffffffffp+471L);
  CHECK (survive_below_powers_of_2 (40));
}

FIX (toward_zero_below_power_of_2, 5,
     "strtold() doesn't hang when it rounds 0.999... toward zero")
{
  static const char *const text = "0.99999999999999999999999999999999999";
  CHECK (fesetround (FE_TOWARDZERO) == 0);
  CHECK (strtold (text, NULL) == 0xf.fffffffffffffffp-4L);
  CHECK (fesetround (FE_DOWNWARD) == 0);
  CHECK (strtold (text, NULL) == 0xf.fffffffffffffffp-4L);
  CHECK (fesetround (FE_UPWARD) == 0);
  CHECK (strtold (text, NULL) == 1);
}

FIX (exact_below_power_of_2, 5,
     "strtold() doesn't round numbers up that a long double can hold")
{
  CHECK (fesetround (FE_UPWARD) == 0);
  CHECK (strtold ("18446744073709551615", NULL) == 18446744073709551615.0L);
  CHECK (strtold ("0.99999999999999999994578989137572477829"
		  "96273599565029144287109375", NULL) == 0xf.fffffffffffffffp-4L);
  CHECK (strtold ("18446744073709551615.0000001", NULL)
	 == 18446744073709551616.0L);
}

FIX (read_back_below_power_of_2, 10,
     "21 digits are enough to read a long double back")
{
  CHECK (strtold ("6.49713110352806201123e-114", NULL)
	 == 0xf.fffffffffffffffp-380L);
  CHECK (survive_below_powers_of_2 (21));
}

FIX (direction_at_limits, 5,
     "strtold() rounds in the right direction if a number is too big or small")
{
  static const struct
  {
    int mode;
    long double big, negative_big, tiny, negative_tiny;
  } tests[] = { { FE_TONEAREST, INFINITY, -INFINITY, 0, -0.0L },
		{ FE_TOWARDZERO, LDBL_MAX, -LDBL_MAX, 0, -0.0L },
		{ FE_UPWARD, INFINITY, -LDBL_MAX, 0x1p-16445L, -0.0L },
		{ FE_DOWNWARD, LDBL_MAX, -INFINITY, 0, -0x1p-16445L } };
  static const struct
  {
    const char *big, *negative_big, *tiny, *negative_tiny;
  } texts[] = { { "1e5000", "-1e5000", "1e-5000", "-1e-5000" },
		{ "1.2e4932", "-1.2e4932", "1e-4951", "-1e-4951" },
		{ "0x1p16384", "-0x1p16384", "0x1p-16500", "-0x1p-16500" } };
  for (size_t i = 0; i < sizeof tests / sizeof *tests; i++)
    {
      CHECK (fesetround (tests[i].mode) == 0);
      for (size_t j = 0; j < sizeof texts / sizeof *texts; j++)
	{
	  errno = 0;
	  CHECK (strtold (texts[j].big, NULL) == tests[i].big);
	  CHECK (errno == ERANGE);
	  errno = 0;
	  CHECK (strtold (texts[j].negative_big, NULL)
		 == tests[i].negative_big);
	  CHECK (errno == ERANGE);
	  errno = 0;
	  CHECK (strtold (texts[j].tiny, NULL) == tests[i].tiny);
	  CHECK (errno == ERANGE);
	  errno = 0;
	  CHECK (strtold (texts[j].negative_tiny, NULL)
		 == tests[i].negative_tiny);
	  CHECK (errno == ERANGE);
	}
    }
}

FIX (subnormal_power_of_2, 5, "strtold() can return a subnormal power of 2")
{
  CHECK (fesetround (FE_UPWARD) == 0);
  CHECK (strtold ("1.681051571556046752949078932066e-4932", NULL)
	 == 0x1p-16383L);
  CHECK (fesetround (FE_DOWNWARD) == 0);
  CHECK (strtold ("1.681051571556046752949078932066e-4932", NULL)
	 == 0x3.fffffffffffffffp-16385L);
}

FIX (exact_subnormal, 5,
     "strtold() doesn't set errno for exact subnormal numbers")
{
  /* This has about 11500 digits. */
  static char text[17000];
  snprintf (text, sizeof text, "%.16445Lf", 0x5p-16445L);
  errno = 0;
  CHECK (strtold (text, NULL) == 0x5p-16445L);
  CHECK (errno == 0);
  CHECK (strtold ("1.8e-4950", NULL) == 0x5p-16445L);
  CHECK (errno == ERANGE);
}

FIX (exponent_and_zeros, 5, "a big exponent can make up for as many zeros")
{
  static char text[30100];
  sprintf (text, ".%020000d1e20001", 0);
  CHECK (strtod (text, NULL) == 1);
  CHECK (strtold (text, NULL) == 1);
  sprintf (text, "-0.%030000d5e+30001", 0);
  CHECK (strtod (text, NULL) == -5);
  CHECK (strtold (text, NULL) == -5);
  sprintf (text, "1%020000d.0e-20000", 0);
  CHECK (strtod (text, NULL) == 1);
  CHECK (strtold (text, NULL) == 1);
}

TEST (huge_exponent, 5, "huge exponents give infinity or 0")
{
  static const char *const exponents[]
    = { "5000", "19999", "20000", "2147483648", "4294967296", "4294967297",
	"99999999999999999999999999999", "000000000000000000000000050000" };
  for (size_t i = 0; i < sizeof exponents / sizeof *exponents; i++)
    {
      char text[80], *end;
      snprintf (text, sizeof text, "12.5e%s", exponents[i]);
      CHECK (strtod (text, &end) == INFINITY && *end == '\0');
      CHECK (strtold (text, &end) == INFINITY && *end == '\0');
      snprintf (text, sizeof text, "12.5e-%s", exponents[i]);
      CHECK (strtod (text, &end) == 0 && *end == '\0');
      CHECK (strtold (text, &end) == 0 && *end == '\0');
      snprintf (text, sizeof text, "0.00e+%s", exponents[i]);
      CHECK (strtod (text, &end) == 0 && *end == '\0');
      CHECK (strtold (text, &end) == 0 && *end == '\0');
    }
}

/* Look for a locale whose decimal point has several bytes, and use it. */
static void
use_long_decimal_point (void)
{
  if (!setlocale (LC_ALL, "ps_AF.UTF-8") && !setlocale (LC_ALL, "ps_AF"))
    SKIP ("there is no locale ps_AF");
  CHECK (strcmp (localeconv ()->decimal_point, "\u066b") == 0);
}

FIX (long_decimal_point, 5, "the decimal point can have several bytes")
{
  static const char *const text = "1234567890\u066b5", *const text_2
    = "123456\u066b7890125x", *const text_3 = "-\u066b000123456789012345678";
  char *end;
  use_long_decimal_point ();
  CHECK (strtod (text, &end) == 1234567890.5 && *end == '\0');
  CHECK (strtold (text, &end) == 1234567890.5 && *end == '\0');
  CHECK (strtod (text_2, &end) == 123456.7890125 && *end == 'x');
  CHECK (strtold (text_2, &end) == 123456.7890125L && *end == 'x');
  CHECK (strtod (text_3, &end) == -.000123456789012345678 && *end == '\0');
  CHECK (strtold (text_3, &end) == -.000123456789012345678L && *end == '\0');
  CHECK (strtod ("1.5", &end) == 1 && *end == '.');
}

/*** float ***/

FIX (float_range, 5,
     "all functions for float set errno if a number is too big or small")
{
  static const struct
  {
    const char *text;
    const wchar_t *wide;
    float value;
    int error;
  } tests[] = { { "1e-50", L"1e-50", 0, ERANGE },
		{ "-1e-40", L"-1e-40", -1e-40f, ERANGE },
		{ "1.401298464324817e-45", L"1.401298464324817e-45",
		  0x1p-149f, ERANGE },
		{ "1e-400", L"1e-400", 0, ERANGE },
		{ "1e39", L"1e39", INFINITY, ERANGE },
		{ "1e400", L"1e400", INFINITY, ERANGE },
		{ "0", L"0", 0, 0 }, { "1.5", L"1.5", 1.5, 0 },
		{ "2e-38", L"2e-38", 2e-38f, 0 }, { "3e38", L"3e38", 3e38f, 0 },
		{ "0x1p-149", L"0x1p-149", 0x1p-149f, 0 },
		{ "0x1.8p-149", L"0x1.8p-149", 0x1p-148f, ERANGE },
		{ "-inf", L"-inf", -INFINITY, 0 } };
  locale_t locale = newlocale (LC_ALL_MASK, "C", (locale_t) 0);
  CHECK (locale);
  for (size_t i = 0; i < sizeof tests / sizeof *tests; i++)
    {
      errno = 0;
      CHECK (strtof (tests[i].text, NULL) == tests[i].value);
      CHECK (errno == tests[i].error);
      errno = 0;
      CHECK (strtof_l (tests[i].text, NULL, locale) == tests[i].value);
      CHECK (errno == tests[i].error);
      errno = 0;
      CHECK (wcstof (tests[i].wide, NULL) == tests[i].value);
      CHECK (errno == tests[i].error);
      errno = 0;
      CHECK (wcstof_l (tests[i].wide, NULL, locale) == tests[i].value);
      CHECK (errno == tests[i].error);
    }
}

/* The first three are just above the middle between two floats, and the fourth
   one just below it, but the nearest double is in the middle. */
FIX (float_once, 5, "the functions for float don't round to double first")
{
  static const struct
  {
    const char *text;
    const wchar_t *wide;
    float value;
  } tests[] = { { "1.0000000596046447753906251",
		  L"1.0000000596046447753906251", 0x1.000002p0f },
		{ "0x1.00000100000000001p0", L"0x1.00000100000000001p0",
		  0x1.000002p0f },
		{ "-114192.25390625000000000000000000001",
		  L"-114192.25390625000000000000000000001", -0x1.be1042p+16f },
		{ "1.0000001788139343261718749",
		  L"1.0000001788139343261718749", 0x1.000002p0f },
		{ "340282356779733661637539395458142568447.9",
		  L"340282356779733661637539395458142568447.9", FLT_MAX } };
  for (size_t i = 0; i < sizeof tests / sizeof *tests; i++)
    {
      errno = 0;
      CHECK (strtof (tests[i].text, NULL) == tests[i].value);
      CHECK (wcstof (tests[i].wide, NULL) == tests[i].value);
      CHECK (errno == 0);
    }
}

FIX (float_direction, 5, "strtof() rounds in the current direction")
{
  static const struct
  {
    int mode;
    float tenth, big, tiny;
  } tests[] = { { FE_TONEAREST, 0x1.99999ap-4f, INFINITY, 0 },
		{ FE_TOWARDZERO, 0x1.999998p-4f, FLT_MAX, 0 },
		{ FE_UPWARD, 0x1.99999ap-4f, INFINITY, 0x1p-149f },
		{ FE_DOWNWARD, 0x1.999998p-4f, FLT_MAX, 0 } };
  for (size_t i = 0; i < sizeof tests / sizeof *tests; i++)
    {
      CHECK (fesetround (tests[i].mode) == 0);
      errno = 0;
      CHECK (strtof ("0.1", NULL) == tests[i].tenth && errno == 0);
      CHECK (strtof ("1e39", NULL) == tests[i].big && errno == ERANGE);
      errno = 0;
      CHECK (strtof ("1e-50", NULL) == tests[i].tiny && errno == ERANGE);
    }
}

FIX (float_nan_sign, 5, "the functions for float keep the sign of \"-nan\"")
{
  locale_t locale = newlocale (LC_ALL_MASK, "C", (locale_t) 0);
  CHECK (locale);
  float values[] = { strtof ("-nan", NULL), strtof_l ("-nan", NULL, locale),
		     wcstof (L"-nan", NULL), wcstof_l (L"-nan", NULL, locale) };
  for (int i = 0; i < 4; i++)
    {
      CHECK (isnan (values[i]) && signbit (values[i]));
    }
  CHECK (isnan (wcstof (L"nan", NULL)) && !signbit (wcstof (L"nan", NULL)));
}

/*** Wide characters ***/

FIX (wide_no_number, 5,
     "without a number, the wide functions set the end to the beginning")
{
  static const wchar_t *const texts[] = { L"  ", L" abc", L"\t-", L"", L"x" };
  for (size_t i = 0; i < sizeof texts / sizeof *texts; i++)
    {
      wchar_t *end;
      CHECK (wcstod (texts[i], &end) == 0 && end == texts[i]);
      CHECK (wcstof (texts[i], &end) == 0 && end == texts[i]);
      CHECK (wcstold (texts[i], &end) == 0 && end == texts[i]);
    }
}

/* Check that the wide functions all find the number 1.5, with n characters. */
static void
check_wide (const wchar_t *text, int n)
{
  wchar_t *end;
  errno = 0;
  CHECK (wcstod (text, &end) == 1.5 && end == text + n);
  CHECK (wcstof (text, &end) == 1.5 && end == text + n);
  CHECK (wcstold (text, &end) == 1.5 && end == text + n);
  CHECK (errno == 0);
}

FIX (wide_text_behind, 5,
     "characters behind a wide number needn't exist in the locale's charset")
{
  static const char *const locales[] = { "C", "en_US.ISO-8859-1", "C.UTF-8" };
  for (int i = 0; i < 3; i++)
    {
      if (setlocale (LC_ALL, locales[i]))
	{
	  check_wide (L"1.5\x20ac", 3);
	  check_wide (L"1.5 \x20ac", 3);
	  check_wide (L" +.15e1\xd55c\xae00", 7);
	  check_wide (L"0x1.8p0 or so \x20ac", 7);
	}
    }
}

FIX (wide_list, 5, "wcstod() doesn't look at all numbers of a list each time")
{
  enum { COUNT = 100000 };
  static wchar_t text[4 * COUNT + 1];
  for (int i = 0; i < COUNT; i++)
    {
      wmemcpy (text + 4 * i, L"1.5,", 4);
    }
  wchar_t *end = text;
  for (int i = 0; i < COUNT; i++)
    {
      CHECK (wcstod (end, &end) == 1.5 && *end++ == ',');
    }
  end = text;
  for (int i = 0; i < COUNT; i++)
    {
      CHECK (wcstold (end, &end) == 1.5 && *end++ == ',');
    }
}

TEST (wide_long_decimal_point, 5,
      "wide functions accept a decimal point that isn't ASCII")
{
  use_long_decimal_point ();
  check_wide (L"1\x66b" L"5", 3);
  check_wide (L" 1\x66b" L"500000000000000000000000 \x66b", 27);
  check_wide (L"1\x66b" L"5\x66b" L"5", 3);
}
