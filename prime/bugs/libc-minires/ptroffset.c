/* dn_comp() with a name that is more than 16383 bytes behind the start of the message: a compression pointer
   has only 14 bits for the offset, so it can't be used. */
#include "dns.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static unsigned char m[65536]; unsigned char *list[20] = {m}, *p; char s[256];
  p = m + 0x0123; p += dn_comp ("wrong.example", p, 100, list, list + 20);	/* 0x4123 & 0x3fff */
  p = m + 0x4123; p += dn_comp ("www.right.test", p, 100, list, list + 20);
  int r = dn_comp ("www.right.test", p, 100, list, list + 20);
  int x = dn_expand (m, p + r, p, s, sizeof s);
  if (x < 0) printf ("BUG: dn_comp() wrote something invalid (%d bytes: %02x %02x)\n", r, p[0], p[1]);
  else printf ("%s: dn_comp() of \"www.right.test\" wrote %d bytes, which dn_expand() expands to \"%s\"\n",
	       strcmp (s, "www.right.test") ? "BUG" : "ok", r, s);
}
