/* no_NO.UTF-8 isn't accepted, although a comment says it is. */
#include <locale.h>
#include <stdio.h>

int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  const char *nb = setlocale (LC_ALL, "nb_NO.UTF-8"), *no = setlocale (LC_ALL, "no_NO.UTF-8");
  printf ("%s setlocale (LC_ALL, \"no_NO.UTF-8\") returned %s, expected the name, as for nb_NO.UTF-8 (%s)\n", no ? "ok" : "BUG", no ? no : "NULL", nb ? nb : "NULL");
}
