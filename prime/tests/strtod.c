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
