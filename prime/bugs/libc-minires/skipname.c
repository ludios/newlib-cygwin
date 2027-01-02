/* dn_skipname() of a name that the end of the message cuts off */
#include "dns.h"
static int bugs;
static void check (const char *what, int r)
{
  printf ("%s: %s returned %d, expected -1\n", r == -1 ? "ok" : (bugs++, "BUG"), what, r);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  /* Here the message ends; what follows isn't part of it. */
  unsigned char a[] = {3, 'w', 'w', 'w',   0, 0, 0}, b[] = {3, 'w', 'w', 'w', 0xc0,   12, 0, 0};
  char s[256];
  check ("dn_skipname() at the end of the message", dn_skipname (b + 4, b + 4));
  check ("dn_skipname() without the final 0", dn_skipname (a, a + 4));
  check ("dn_skipname() with half of a pointer", dn_skipname (b, b + 5));
  check ("dn_expand() without the final 0", dn_expand (a, a + 4, a, s, sizeof s));
}
