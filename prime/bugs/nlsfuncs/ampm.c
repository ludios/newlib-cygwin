/* strftime ("%r") is the same in the morning and in the evening, or empty. */
#include <locale.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

int main ()
{
  static const char *const l[] = { "en_GB.UTF-8", "hi_IN.UTF-8", "fa_IR.UTF-8" };
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int i = 0; i < 3; i++)
    {
      struct tm am = { .tm_hour = 8, .tm_mday = 1 }, pm = { .tm_hour = 20, .tm_mday = 1 };
      char a[100] = "", p[100] = "", q[100] = "";
      setlocale (LC_ALL, l[i]);
      strftime (a, sizeof a, "%r", &am);
      strftime (p, sizeof p, "%r", &pm);
      strftime (q, sizeof q, "%p", &pm);
      printf ("%s %s: %%r is \"%s\" at 8:00 and \"%s\" at 20:00, %%p is \"%s\", expected %s\n",
	      (i < 2 ? strcmp (a, p) != 0 : *a != 0) ? "ok" : "BUG", l[i], a, p, q, i < 2 ? "times that differ" : "a time");
    }
}
