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
