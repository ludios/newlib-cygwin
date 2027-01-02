/* "#" without decimals writes one fill character too many, except with "^". */
#include "common.h"
int main ()
{
  char b[200];
  setvbuf (stdout, NULL, _IONBF, 0);
  set ("en_US.UTF-8");
  strfmon (b, sizeof b, "%=*!#5.0n", 12345.0);
  char *got = b + strspn (b, " ");	/* Linux leaves room for the sign */
  check ("strfmon (\"%=*!#5.0n\", 12345.0)", got, "12,345");
  strfmon (b, sizeof b, "%=*!#5.0n", 123.0);
  got = b + strspn (b, " ");
  check ("strfmon (\"%=*!#5.0n\", 123.0)", got, "***123");
  strfmon (b, sizeof b, "%=*!^#5.0n", 123.0);
  got = b + strspn (b, " ");
  check ("strfmon (\"%=*!^#5.0n\", 123.0)", got, "**123");
}
