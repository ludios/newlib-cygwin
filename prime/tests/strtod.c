/* strtod.c: strtod(), strtof(), strtold() and their wide-character variants */

#include "test.h"
#include <float.h>
#include <math.h>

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
