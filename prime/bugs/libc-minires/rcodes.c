/* res_send() must return the answer of the server, whatever it is: it is res_query() that looks at it. */
#include "dns.h"
static int cb (unsigned char *m, int len, int i) { return ns_answer (m, len, strncmp (ns_name (m, len), "nodata", 6) ? NXDOMAIN : 0, NULL); }
static void check (const char *what, const char *name)
{
  unsigned char q[512], a[512] = {0};
  int l = res_mkquery (QUERY, name, 1, 1, NULL, 0, NULL, q, sizeof q), r = res_send (q, l, a, sizeof a);
  printf ("%s: res_send(), %s: returned %d (rcode %d); expected: the length of the answer, %d\n",
	  r > 0 ? "ok" : "BUG", what, r, a[3] & 15, (int) strlen (name) + 18);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct ns n = ns_open (); ns_cb = cb; ns_start (&n, ns_loop); use_ns (&n, 1);
  check ("the name doesn't exist", "missing.example.com");
  check ("no such record", "nodata.example.com");
  kill (n.pid, 9); rm_conf ();
}
