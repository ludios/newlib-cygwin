/* Languages with three letters are mixed up with those with two. */
#include <langinfo.h>
#include <locale.h>
#include <stdio.h>
#include <string.h>

int main ()
{
  char ti[100];
  setvbuf (stdout, NULL, _IONBF, 0);
  setlocale (LC_ALL, "ti_ER.UTF-8");
  strcpy (ti, nl_langinfo (DAY_2));
  setlocale (LC_ALL, "tig_ER.UTF-8");
  printf ("%s DAY_2 of tig_ER (Tigre) is %s, and of ti_ER (Tigrinya) %s, expected different ones\n", strcmp (ti, nl_langinfo (DAY_2)) ? "ok" : "BUG", nl_langinfo (DAY_2), ti);
  setlocale (LC_ALL, "sa_IN.UTF-8");
  strcpy (ti, nl_langinfo (DAY_2));
  setlocale (LC_ALL, "sat_IN.UTF-8");
  printf ("%s DAY_2 of sat_IN (Santali) is %s, and of sa_IN (Sanskrit) %s, expected different ones\n", strcmp (ti, nl_langinfo (DAY_2)) ? "ok" : "BUG", nl_langinfo (DAY_2), ti);
  const char *r = setlocale (LC_ALL, "enx_US.UTF-8");
  printf ("%s setlocale (LC_ALL, \"enx_US.UTF-8\") returned %s, expected NULL\n", r ? "BUG" : "ok", r ? r : "NULL");
}
