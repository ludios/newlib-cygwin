/* dn_expand() of a compressed name that points to itself, as a hostile DNS server can send it */
#include "dns.h"
static void expand (void)
{
  unsigned char m[14] = {0}; char s[256];
  m[12] = 0xc0; m[13] = 12;
  int r = dn_expand (m, m + 14, m + 12, s, sizeof s);
  printf ("dn_expand returned %d\n", r);
}
static int cb (unsigned char *m, int len, int i)
{
  len = ns_answer (m, len, 0, "1.2.3.4");
  m[len - 15] = len - 16;		/* the name of the answer points to itself */
  return len;
}
static void byname (void)
{
  struct hostent *h = gethostbyname2 ("www.example.com", AF_INET);
  printf ("gethostbyname2 returned %p, h_errno %d\n", h, h_errno);
}
static void try (const char *name, void f (void))
{
  if (run (f, 4) < 0) printf ("BUG: %s hangs; expected: it fails at once\n", name);
  else printf ("ok: %s returned\n", name);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  try ("dn_expand()", expand);
#ifdef __CYGWIN__	/* glibc's asks the server in /etc/resolv.conf */
  struct ns n = ns_open (); ns_cb = cb; ns_start (&n, ns_loop); use_ns (&n, 1);
  try ("gethostbyname2()", byname);
  kill (n.pid, 9); rm_conf ();
#endif
}
