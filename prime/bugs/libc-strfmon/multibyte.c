/* Only the first byte of mon_thousands_sep and mon_decimal_point is written. */
#include "common.h"
int main ()
{
  char b[200], e[200];
  wchar_t w[200];
  setvbuf (stdout, NULL, _IONBF, 0);
  static const char *names[] = { "fr_FR.UTF-8", "de_CH.UTF-8", "ru_RU.UTF-8", "pl_PL.UTF-8", "ps_AF.UTF-8" };
  for (int i = 0; i < 5; i++)
    {
      char what[100];
      set (names[i]);
      struct lconv *l = localeconv ();
      strfmon (b, sizeof b, "%!(.2n", 1234.57);
      snprintf (e, sizeof e, "1%s234%s57", l->mon_thousands_sep, l->mon_decimal_point);
      snprintf (what, sizeof what, "%s: strfmon (\"%%!(.2n\", 1234.57)", names[i]);
      const char *got = b;
      while (*got == ' ') got++;	/* glibc writes a blank in de_CH */
      check (what, got, e);
      if (mbstowcs (w, b, 200) == (size_t) -1)
	printf ("BUG %s: the result isn't valid UTF-8\n", names[i]);
    }
}
