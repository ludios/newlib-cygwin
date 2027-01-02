/* If the charset doesn't have the separator, numbers have none. */
#include <locale.h>
#include <stdio.h>
#include <string.h>

int main ()
{
  static const char *const l[][2] = { { "fr_FR", "\xa0" }, { "de_CH", "'" } };	/* ISO-8859-1 */
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int i = 0; i < 2; i++)
    {
      setlocale (LC_ALL, l[i][0]);
      const char *t = localeconv ()->thousands_sep;
      printf ("%s thousands_sep of %s has %zu bytes, expected 1 (\\x%02x): %'d\n", *t ? "ok" : "BUG", l[i][0], strlen (t), (unsigned char) l[i][1][0], 1234567);
    }
  setlocale (LC_ALL, "ps_AF.ISO-8859-6");
  const char *d = localeconv ()->decimal_point;
  printf ("%s decimal_point of ps_AF.ISO-8859-6 has %zu bytes, expected 1: 1.5 is printed as %.1f\n", *d ? "ok" : "BUG", strlen (d), 1.5);
}
