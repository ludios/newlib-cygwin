/* In the C locale, negative amounts are written in parentheses. */
#include "common.h"
int main ()
{
  char b[200];
  setvbuf (stdout, NULL, _IONBF, 0);
  strfmon (b, sizeof b, "%n", -12.5);
  check ("strfmon (\"%n\", -12.5)", b, "-12.50");
}
