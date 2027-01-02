/* strfmon_l() takes only the symbols from its locale, the rest from the current one. */
#include "common.h"
int main ()
{
  char b[200];
  setvbuf (stdout, NULL, _IONBF, 0);
  locale_t de = newlocale (LC_ALL_MASK, "de_DE.UTF-8", 0), c = newlocale (LC_ALL_MASK, "C", 0);
  if (!de || !c) { puts ("no locale"); return 1; }
  strfmon_l (b, sizeof b, de, "%n", 1234.5);
  check ("in C: strfmon_l (de_DE, \"%n\", 1234.5)", b, "1.234,50 \u20ac");
  set ("de_DE.UTF-8");
  strfmon_l (b, sizeof b, c, "%n", 1234.5);
  check ("in de_DE: strfmon_l (C, \"%n\", 1234.5)", b, "1234.50");
}
