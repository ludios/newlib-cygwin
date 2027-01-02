/* Locales whose language has two scripts on Windows get the wrong one. */
#include <langinfo.h>
#include <locale.h>
#include <stdio.h>
#include <string.h>

int main ()
{
  /* The names of Sunday of glibc, or a part of them. */
  static const char *const t[][2] = {
    { "az_AZ.UTF-8", "bazar" }, { "bs_BA.UTF-8", "edjelja" }, { "uz_UZ.UTF-8", "akshanba" }, { "ff_SN.UTF-8", "dewo" },
  };
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int i = 0; i < 4; i++)
    {
      const char *r = setlocale (LC_ALL, t[i][0]), *d = nl_langinfo (DAY_1);
      printf ("%s %s: DAY_1 is %s, expected Latin letters: %s\n", r && d[0] > 0 ? "ok" : "BUG", t[i][0], r ? d : "(no locale)", t[i][1]);
    }
  setlocale (LC_ALL, "zh_HK.UTF-8");
  const char *c = localeconv ()->currency_symbol;
  printf ("%s zh_HK.UTF-8: currency_symbol is %s, expected HK$, as in Windows' zh-HK (zh-Hans-HK has $)\n", strcmp (c, "HK$") ? "BUG" : "ok", c);
}
