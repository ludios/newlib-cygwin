/* res_query() for a NULL record must return it, or fail, but not an empty answer. */
#include "fake.h"
static uc *answer (struct query *q, uc *p) { q->m[7] = 1; return put_rr (p, NULL, 10, 60, "abcde", 5); }
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  start_server ();
  uc a[512]; int r = res_query ("www.test", 1, ns_t_null, a, sizeof a);
  printf ("%s: res_query() returned %d, with %d question and %d records; expected: -1, or 1 question and 1 record\n", r >= 0 && !a[7] ? "BUG" : "ok", r, a[5], a[7]);
  stop_server ();
}
