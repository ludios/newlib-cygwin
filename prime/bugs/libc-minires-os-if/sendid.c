/* The answer of res_send() must have the same id as the query. */
#include "fake.h"
static uc *answer (struct query *q, uc *p) { q->m[7] = 1; return put_rr (p, NULL, 1, 60, "\1\2\3\4", 4); }
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  start_server ();
  uc q[512], a[512];
  int n = res_mkquery (ns_o_query, "www.test", 1, 1, NULL, 0, NULL, q, sizeof q);
  q[0] = 0x12; q[1] = 0x34;
  int r = res_send (q, n, a, sizeof a);
  if (r < 0) { printf ("res_send: %d\n", r); return 2; }
  printf ("%s: id of the query: %02x%02x, id of the answer: %02x%02x; expected: the same\n", memcmp (q, a, 2) ? "BUG" : "ok", q[0], q[1], a[0], a[1]);
  stop_server ();
}
