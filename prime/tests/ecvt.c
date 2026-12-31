/* ecvt.c: ecvt(), fcvt() and gcvt(), which write a number as decimal digits */

#include "test.h"
#include <math.h>

#ifdef __CYGWIN__
/* stdlib.h only declares them for programs that want an older POSIX. */
char *ecvt (double, int, int *, int *);
char *fcvt (double, int, int *, int *);
char *gcvt (double, int, char *);
#endif
typedef char *convert (double, int, int *, int *);

/* Whether ecvt() or fcvt() returns these digits, and says where the decimal
   point is. */
static bool
gives (convert *function, double value, int count, const char *digits,
       int point)
{
  int decpt, sign;
  const char *result = function (value, count, &decpt, &sign);
  if (strcmp (result, digits) == 0 && decpt == point
      && !sign == !signbit (value))
    {
      return true;
    }
  fprintf (stderr, "        %.17g, %d: \"%.40s\", %d, %d\n", value, count,
	   result, decpt, sign);
  return false;
}

/*** ecvt() and fcvt() ***/

TEST (digits, 10, "ecvt() and fcvt() return that many digits")
{
  CHECK (gives (ecvt, 3.14159, 3, "314", 1));
  CHECK (gives (ecvt, -1234.5, 6, "123450", 4));
  CHECK (gives (ecvt, 0.00015, 2, "15", -3));
  CHECK (gives (ecvt, 99.96, 5, "99960", 2));
  CHECK (gives (ecvt, 0, 3, "000", 1));
  CHECK (gives (ecvt, -0.0, 1, "0", 1));

  CHECK (gives (fcvt, 3.14159, 3, "3142", 1));
  CHECK (gives (fcvt, -1234.5, 2, "123450", 4));
  CHECK (gives (fcvt, 0.00017, 4, "2", -3));
  CHECK (gives (fcvt, 0.00015, 2, "", -2));
  CHECK (gives (fcvt, 99.96, 1, "1000", 3));
  CHECK (gives (fcvt, 0, 3, "0000", 1));
  CHECK (gives (fcvt, 2.5, 0, "2", 1));
}

FIX (fcvt_large, 10, "fcvt() doesn't write behind its buffer for large numbers")
{
  char *blocks[10], expected[400], filled[100];
  memset (filled, 'x', sizeof filled);
  CHECK (gives (fcvt, 1, 0, "1", 1));
  for (int i = 0; i < 10; i++)
    {
      CHECK ((blocks[i] = malloc (sizeof filled)));
      memcpy (blocks[i], filled, sizeof filled);
    }
  CHECK (snprintf (expected, sizeof expected, "%.0f", 1e300) == 301);
  CHECK (gives (fcvt, 1e300, 0, expected, 301));
  strcat (expected, "00");
  CHECK (gives (fcvt, 1e300, 2, expected, 301));
  for (int i = 0; i < 10; i++)
    {
      CHECK (memcmp (blocks[i], filled, sizeof filled) == 0);
    }
}

FIX (infinite, 10, "ecvt() and fcvt() add no zeros to \"inf\" and \"nan\"")
{
  static const struct { double value; const char *name; } cases[] = {
    { INFINITY, "inf" }, { -INFINITY, "-inf" }, { NAN, "nan" }, { -NAN, "-nan" }
  };
  int decpt, sign;
  for (int i = 0; i < 4; i++)
    {
      for (int count = 1; count < 20; count += 6)
	{
	  /* The sign is in the text. */
	  CHECK (strcmp (ecvt (cases[i].value, count, &decpt, &sign),
			 cases[i].name) == 0 && decpt == 0 && sign == 0);
	  CHECK (strcmp (fcvt (cases[i].value, count, &decpt, &sign),
			 cases[i].name) == 0 && decpt == 0 && sign == 0);
	}
    }
}

FIX (few_digits, 10, "ecvt() and fcvt() can round to 0 digits, or to tens")
{
  CHECK (gives (ecvt, 1.5, 0, "", 1));
  CHECK (gives (ecvt, -123.4, 0, "", 3));
  CHECK (gives (ecvt, 0.05, -1, "", -1));
  CHECK (gives (ecvt, 0, 0, "", 1));
  CHECK (gives (fcvt, 0.3, 0, "0", 1));
  CHECK (gives (fcvt, -12345, -2, "12300", 5));
  CHECK (gives (fcvt, 12399.5, -2, "12400", 5));
  CHECK (gives (fcvt, 996, -1, "1000", 4));
  /* One digit is always left. */
  CHECK (gives (fcvt, 126.71, -4, "100", 3));
  CHECK (gives (fcvt, 600, -3, "600", 3));
  CHECK (gives (fcvt, 0.3, -1, "0", 1));
  CHECK (gives (fcvt, 7e15, INT_MIN, "7000000000000000", 16));
}

FIX (too_many_digits, 10, "ecvt() and fcvt() return fewer digits than INT_MAX")
{
  int decpt, sign;
  CHECK (strncmp (ecvt (1.5, INT_MAX, &decpt, &sign), "1500000", 7) == 0);
  CHECK (decpt == 1);
  CHECK (strncmp (fcvt (12.5, INT_MAX, &decpt, &sign), "1250000", 7) == 0);
  CHECK (decpt == 2);
}

#ifdef __CYGWIN__
TEST (exact, 10, "ecvt() and fcvt() return all digits of a number")
{
  /* glibc returns up to 17 of them. */
  int decpt, sign;
  CHECK (gives (ecvt, 0.1, 60, "1000000000000000055511151231257827021181583404"
		"54101562500000", 0));
  CHECK (gives (fcvt, 1e23, 1, "999999999999999916113920", 23));
  CHECK (strlen (fcvt (0x1p-1074, 1074, &decpt, &sign)) == 751);
  CHECK (decpt == -323);
}
#endif

/*** gcvt() ***/

/* Whether gcvt() writes the same as printf ("%.*g") */
static bool
like_printf (double value, int count)
{
  char result[100], expected[100];
  snprintf (expected, sizeof expected, "%.*g", count, value);
  CHECK (gcvt (value, count, result) == result);
  if (strcmp (result, expected) == 0)
    {
      return true;
    }
  fprintf (stderr, "        %.17g, %d: \"%s\", not \"%s\"\n", value, count,
	   result, expected);
  return false;
}

TEST (gcvt, 10, "gcvt() chooses a format like printf()")
{
  CHECK (like_printf (0, 5));
  CHECK (like_printf (3.14159, 3));
  CHECK (like_printf (1234.5, 10));
  CHECK (like_printf (123456, 6));
  CHECK (like_printf (1234567, 6));
  CHECK (like_printf (0.00012345, 3));
  CHECK (like_printf (0.000012345, 3));
  CHECK (like_printf (1.5e300, 17));
  CHECK (like_printf (0x1p-1074, 17));
}

FIX (gcvt_zeros, 10, "gcvt() removes the zero of a number that is rounded down")
{
  CHECK (like_printf (3505, 3));
  CHECK (like_printf (50500, 2));
}

FIX (gcvt_rounds, 10, "gcvt() chooses the format for the rounded number")
{
  CHECK (like_printf (999999.5, 6));
  CHECK (like_printf (99.7, 2));
  CHECK (like_printf (0.0001, 6));
  CHECK (like_printf (0.000099996, 4));
}

FIX (gcvt_count, 10, "gcvt() writes the right number of digits")
{
  CHECK (like_printf (-0.5, 1));
  CHECK (like_printf (-1234.5678, 6));
  CHECK (like_printf (0.5, 0));
  CHECK (like_printf (77, 0));
  CHECK (like_printf (1.23456789, -1));

  char result[10];
  CHECK (strcmp (gcvt (0.75, INT_MAX, result), "0.75") == 0);
}

FIX (gcvt_infinite, 10, "gcvt() writes \"inf\", \"nan\" and \"-0\"")
{
  CHECK (like_printf (INFINITY, 1));
  CHECK (like_printf (-INFINITY, 10));
  CHECK (like_printf (NAN, 5));
  CHECK (like_printf (-NAN, 5));
  CHECK (like_printf (-0.0, 5));
}
