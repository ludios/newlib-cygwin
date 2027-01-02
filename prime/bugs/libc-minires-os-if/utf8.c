/* Names and TXT records with UTF-8 must arrive unchanged, as with glibc. */
#include "fake.h"
#define TXT "\13Gr\303\274\303\237e \346\227\245"
static uc *answer (struct query *q, uc *p)
{
  q->m[7] = 1; uc n[100];
  if (q->type == 16) return put_rr (p, NULL, 16, 60, TXT, sizeof TXT - 1);
  if (q->type == 12) return put_rr (p, NULL, 12, 60, n, put_name (n, "B\303\274ro._ipp._tcp") - n);
  if (!strcmp (q->name, "b\303\274ro.test")) return put_rr (p, NULL, 1, 60, "\1\2\3\4", 4);
  printf ("  (the server was asked for \"%s\")\n", q->name); q->m[7] = 0; q->m[3] |= 3; return p;
}
static void test (const char *name, int type, const char *want)
{
  uc a[512]; int r = res_query (name, 1, type, a, sizeof a), n = strlen (want);
  const uc *d = a + 12; if (r > 0) { d += dn_skipname (d, a + r) + 4; d += dn_skipname (d, a + r) + 10; }
  int ok = r > 0 && !memcmp (d, want, n);
  printf ("%s: type %d of \"%s\": ", ok ? "ok" : "BUG", type, name);
  if (r < 0) printf ("error, h_errno %d", h_errno); else print_bytes (d, d[-2] << 8 | d[-1]);
  printf ("; expected: "); print_bytes ((uc *) want, n); printf ("\n");
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  start_server ();
  test ("txt.test", 16, TXT); test ("_ipp._tcp.test", 12, "\5B\303\274ro\4_ipp\4_tcp"); test ("b\303\274ro.test", 1, "\1\2\3\4");
  stop_server ();
}
