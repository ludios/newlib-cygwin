/* If the DNS server can't be reached at the moment, h_errno must be TRY_AGAIN. */
#include "fake.h"
static uc *answer (struct query *q, uc *p) { return NULL; }
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  start_server (); stop_server (); usleep (300000);	/* Now nobody listens on its port */
  uc a[512]; h_errno = 0;
  int r = res_query ("www.test", 1, 1, a, sizeof a);
  printf ("%s: res_query() with a DNS server that isn't running: %d, h_errno %d (%s); expected: -1, %d (TRY_AGAIN)\n",
	  h_errno == TRY_AGAIN ? "ok" : "BUG", r, h_errno, h_errno == NO_RECOVERY ? "NO_RECOVERY" : "?", TRY_AGAIN);
}
