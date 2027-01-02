/* A signal with a handler arrives while res_query() waits for the answer. */
#include "dns.h"
static int cb (unsigned char *m, int len, int i) { usleep (700000); return ns_answer (m, len, 0, "1.2.3.4"); }
static volatile int got;
static void h (int s) { got++; }
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct ns n = ns_open (); ns_cb = cb; ns_start (&n, ns_loop); use_ns (&n, 1);
  signal (SIGUSR1, h);		/* with SA_RESTART */
  pid_t me = getpid (), pid = fork ();
  if (!pid) { usleep (300000); kill (me, SIGUSR1); _exit (0); }
  unsigned char a[512]; int r = res_query ("www.example.com", 1, 1, a, sizeof a);
  printf ("%s: a signal (%d) during res_query(): it returned %d (h_errno %d, %s); expected: an answer\n",
	  r > 0 ? "ok" : "BUG", got, r, h_errno, r > 0 ? "" : strerror (errno));
  kill (n.pid, 9); rm_conf ();
}
