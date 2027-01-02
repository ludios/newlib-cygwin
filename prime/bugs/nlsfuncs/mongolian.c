/* mn_MN uses the traditional Mongolian script instead of Cyrillic. */
#include <langinfo.h>
#include <locale.h>
#include <stdio.h>
#include <string.h>

int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  const char *r = setlocale (LC_ALL, "mn_MN.UTF-8"), *d = nl_langinfo (DAY_1);
  printf ("%s DAY_1 of %s is %s (U+%04X...), expected Cyrillic, as with glibc: \u041d\u044f\u043c, or Windows' mn-MN: \u043d\u044f\u043c\n",
	  (d[0] & 0xfc) == 0xd0 ? "ok" : "BUG", r ? r : "(failed)", d, ((d[0] & 15) << 12) | ((d[1] & 63) << 6) | (d[2] & 63));
}
