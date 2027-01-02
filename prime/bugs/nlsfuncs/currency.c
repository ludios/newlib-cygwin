/* If the charset has no euro sign, currency_symbol is "EUR " with a blank. */
#include <locale.h>
#include <monetary.h>
#include <stdio.h>
#include <string.h>

int main ()
{
  char b[100];
  setvbuf (stdout, NULL, _IONBF, 0);
  setlocale (LC_ALL, "de_DE");	/* ISO-8859-1 */
  strfmon (b, sizeof b, "%n", 1.5);
  const char *c = localeconv ()->currency_symbol;
  printf ("%s currency_symbol is \"%s\", expected \"EUR\"; strfmon (\"%%n\") writes \"%s\", expected \"1,50 EUR\"\n", strcmp (c, "EUR") ? "BUG" : "ok", c, b);
}
