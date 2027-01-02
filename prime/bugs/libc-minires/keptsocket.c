/* res_query() leaves its UDP socket open, and remembers only the number of the descriptor. Later calls
   use and close that number, although the program may have something else there. */
#include "dns.h"
#include <sys/stat.h>
static int cb (unsigned char *m, int len, int i) { return ns_answer (m, len, 0, "1.2.3.4"); }
static unsigned char a[512];
static int query (void) { return res_query ("www.example.com", 1, 1, a, sizeof a); }
static void close_all (void) { for (int i = 3; i < 300; i++) close (i); }
static int count (void) { int n = 0; for (int i = 0; i < 300; i++) n += fcntl (i, F_GETFD) != -1; return n; }

/* What a daemon does: a child closes all descriptors, and opens its own. */
static void daemon_child (void)
{
  close_all ();
  int log = open ("/tmp/keptsocket.log", O_WRONLY | O_CREAT | O_TRUNC, 0600);
  query ();
  struct stat st; fstat (log, &st);
  if (!S_ISREG (st.st_mode)) printf ("BUG: res_query() in a child closed the program's log file, descriptor %d, and put its socket there; expected: it stays open\n", log);
  else printf ("ok: res_query() in a child left the program's log file open\n");
  unlink ("/tmp/keptsocket.log");
}
/* The same without fork(): then the lookups fail */
static void closed (void)
{
  query (); close_all ();
  int r1 = query (), r2 = query ();
  printf ("%s: after closing all descriptors, res_query() returned %d, then %d (%s); expected: an answer\n", r2 > 0 ? "ok" : "BUG", r1, r2, r2 > 0 ? "" : strerror (errno));
}
/* Programs call res_init() to read a changed resolv.conf */
static void leak (struct ns *n)
{
  int c = count ();
  for (int i = 0; i < 50; i++) { use_ns (n, 1); if (query () < 0) die ("res_query"); }
  c = count () - c;
  printf ("%s: 50 times res_init() and res_query() left %d more descriptors open; expected 0\n", c > 1 ? "BUG" : "ok", c);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct ns n = ns_open (); ns_cb = cb; ns_start (&n, ns_loop); use_ns (&n, 1);
  if (query () < 0) die ("res_query");
  run (daemon_child, 10);
  run (closed, 15);
  leak (&n);
  kill (n.pid, 9); rm_conf ();
}
