/* dn_comp() with a full list of names: it writes a NULL behind the end of the list.
   As in BIND and glibc, lastdnptr points behind the last element of the array. */
#include "dns.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  unsigned char m[512] = {0}, *p = m + 12;
  struct { unsigned char *list[4], *next; } s;
  s.list[0] = m; s.list[1] = NULL; s.next = (unsigned char *) "untouched";
  for (int i = 0; i < 5; i++)
    {
      char name[20]; sprintf (name, "host%d", i);
      int r = dn_comp (name, p, m + sizeof m - p, s.list, s.list + 4);
      if (r < 0) die ("dn_comp");
      p += r;
      if (s.next == NULL)
	{ printf ("BUG: call %d of dn_comp() wrote NULL behind the end of dnptrs[4]; expected: no change there\n", i + 1); return 0; }
    }
  printf ("ok: dn_comp() doesn't write behind the end of dnptrs[4]\n");
}
