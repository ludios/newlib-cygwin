/* Ask for the name servers of the root zone, without /etc/resolv.conf, i.e. with Windows' resolver */
#include "dns.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  rm_conf ();
  unsigned char q[512], a[4096];
  int r = res_query (".", 1, 2, a, sizeof a), h = h_errno;
  int r2 = res_query (".", 1, 2, a, sizeof a);
  printf ("%s: res_query (\".\", C_IN, T_NS) as the first lookup of a program returned %d (h_errno %d), then the same returned %d; expected: the answer both times\n",
	  r <= 0 ? "BUG" : "ok", r, h, r2);
  int l = res_mkquery (QUERY, ".", 1, 2, NULL, 0, NULL, q, sizeof q), s = res_send (q, l, a, sizeof a);
  printf ("%s: res_mkquery() and res_send() of the same: returned %d (h_errno %d); expected: the answer\n", s <= 0 ? "BUG" : "ok", s, h_errno);
}
