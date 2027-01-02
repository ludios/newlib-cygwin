/* After a conversion with a width, the next one in the same format gets extra blanks. */
#include "common.h"
int main ()
{
  char b[200];
  setvbuf (stdout, NULL, _IONBF, 0);
  set ("en_US.UTF-8");
  strfmon (b, sizeof b, "%12n|%12n", 1234.5, 2345.5);
  check ("strfmon (\"%12n|%12n\", 1234.5, 2345.5)", b, "   $1,234.50|   $2,345.50");
  strfmon (b, sizeof b, "%10n|%n", 1.5, 2.5);
  check ("strfmon (\"%10n|%n\", 1.5, 2.5)", b, "     $1.50|$2.50");
  /* The extra blanks can also make it fail. */
  errno = 0;
  ssize_t r = strfmon (b, 20, "%12n %n", 1.5, 2.5);
  printf ("%s strfmon (b, 20, \"%%12n %%n\") returns %zd, errno %d, expected 18\n", r == 18 ? "ok" : "BUG", r, errno);
}
