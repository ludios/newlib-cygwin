/* "%i" writes int_curr_symbol with its fourth character, a blank. */
#include "common.h"
int main ()
{
  char b[200];
  setvbuf (stdout, NULL, _IONBF, 0);
  set ("de_DE.UTF-8");
  strfmon (b, sizeof b, "%i", 1.5);
  check ("de_DE: strfmon (\"%i\", 1.5)", b, "1,50 EUR");
  set ("de_CH.UTF-8");
  strfmon (b, sizeof b, "%i", 1.5);
  check ("de_CH: strfmon (\"%i\", 1.5)", b, "CHF 1.50");
  set ("en_US.UTF-8");
  strfmon (b, sizeof b, "%i", 1.5);
  check ("en_US: strfmon (\"%i\", 1.5)", b, "USD 1.50");
}
