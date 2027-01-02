/* A program adds an OPT record (EDNS) to its query, to get larger answers, or lets the server change the case. */
#include "dns.h"
static int lower;
static int cb (unsigned char *m, int len, int i)
{
  if (lower) for (int j = 12; m[j]; j++) if (m[j] >= 'A' && m[j] <= 'Z') m[j] += 32;
  return ns_answer (m, len, 0, "1.2.3.4");
}
static void check (const char *what, unsigned char *q, int l)
{
  unsigned char a[512]; double t = now (); int r = res_send (q, l, a, sizeof a);
  printf ("%s: %s: res_send() returned %d (h_errno %d) after %.1f s; expected: the answer, %d bytes\n", r > 0 ? "ok" : "BUG", what, r, h_errno, now () - t, 49);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  unsigned char q[512];
  for (lower = 0; lower < 2; lower++)
    {
      struct ns n = ns_open (); ns_cb = cb; ns_start (&n, ns_loop); use_ns (&n, 1);
      int l = res_mkquery (QUERY, lower ? "WWW.example.com" : "www.example.com", 1, 1, NULL, 0, NULL, q, sizeof q);
      if (!lower)
	{
	  check ("plain query", q, l);
	  l = 12 + 17 + 4;
	  static const unsigned char opt[11] = {0, 0, 41, 0x10, 0};	/* 4096 bytes */
	  memcpy (q + l, opt, 11); l += 11; q[11] = 1;
	}
      check (lower ? "the server answers in lower case" : "query with an OPT record", q, l);
      kill (n.pid, 9);
    }
  rm_conf ();
}
