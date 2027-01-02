/* With "!", the minus sign is lost in locales with n_sign_posn == 4. */
#include "common.h"
int main ()
{
  char b[200];
  setvbuf (stdout, NULL, _IONBF, 0);
  static const char *names[] = { "nl_NL.UTF-8", "de_CH.UTF-8", "hi_IN.UTF-8", "ja_JP.UTF-8" };
  for (int i = 0; i < 4; i++)
    {
      if (!setlocale (LC_ALL, names[i])) { printf ("no locale %s\n", names[i]); continue; }
      strfmon (b, sizeof b, "%!n", -12.0);
      printf ("%s %s (n_sign_posn %d): strfmon (\"%%!n\", -12.0) writes \"%s\", expected something with \"-\"\n",
	      strchr (b, '-') ? "ok" : "BUG", names[i], localeconv ()->n_sign_posn, b);
    }
}
