/* With @cjknarrow, but without a charset, LC_MESSAGES and a part of LC_TIME are lost. */
#include <langinfo.h>
#include <locale.h>
#include <stdio.h>
#include <string.h>

int main ()
{
  char y[100], x[100];
  setvbuf (stdout, NULL, _IONBF, 0);
  setlocale (LC_ALL, "fr_FR");
  strcpy (y, nl_langinfo (YESEXPR));
  const char *r = setlocale (LC_ALL, "fr_FR@cjkwide");
  printf ("%s YESEXPR of %s is %s, expected %s, as in fr_FR\n", strcmp (y, nl_langinfo (YESEXPR)) ? "BUG" : "ok", r, nl_langinfo (YESEXPR), y);
  setlocale (LC_ALL, "ja_JP");
  strcpy (y, nl_langinfo (YESEXPR));
  strcpy (x, nl_langinfo (ERA_D_FMT));
  r = setlocale (LC_ALL, "ja_JP@cjknarrow");
  printf ("%s YESEXPR of %s is %zu bytes long, expected %zu; ERA_D_FMT %zu, expected %zu, as in ja_JP\n", strcmp (y, nl_langinfo (YESEXPR)) || strcmp (x, nl_langinfo (ERA_D_FMT)) ? "BUG" : "ok", r, strlen (nl_langinfo (YESEXPR)), strlen (y), strlen (nl_langinfo (ERA_D_FMT)), strlen (x));
}
