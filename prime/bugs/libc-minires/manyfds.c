/* res_query() in a process that already has more than 1024 descriptors: it uses an fd_set for 1024
   on the stack, so select() sees what was on the stack behind it, too. */
#include "dns.h"
#include <sys/resource.h>
static int cb (unsigned char *m, int len, int i) { return ns_answer (m, len, 0, "1.2.3.4"); }
static int fds;
/* Any earlier call leaves something on the stack */
static void __attribute__ ((noinline)) dirty (void)
{
  char b[16384]; memset (b, 0xff, sizeof b); __asm__ volatile ("" :: "r" (b) : "memory");
}
static void query (void)
{
  int i; unsigned char a[512];
  do i = open ("/dev/null", O_RDONLY); while (i >= 0 && i < fds - 1);
  if (i < 0) die ("open");
  dirty ();
  int r = res_query ("www.example.com", 1, 1, a, sizeof a);
  if (r < 0) { printf ("res_query: %d, h_errno %d, %s\n", r, h_errno, strerror (errno)); _exit (1); }
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct rlimit l; getrlimit (RLIMIT_NOFILE, &l); l.rlim_cur = l.rlim_max; setrlimit (RLIMIT_NOFILE, &l);
  struct ns n = ns_open (); ns_cb = cb; ns_start (&n, ns_loop); use_ns (&n, 1);
  for (fds = 1000; fds < 3190; fds += fds < 1088 ? 44 : 600)
    {
      int st = run (query, 8);
      if (!st) printf ("ok: res_query() works with %d open descriptors\n", fds);
      else if (st < 0) printf ("BUG: with %d open descriptors, res_query() hangs\n", fds);
      else if (WIFSIGNALED (st)) printf ("BUG: with %d open descriptors, res_query() crashes with signal %d; expected: an answer\n", fds, WTERMSIG (st));
      else printf ("BUG: with %d open descriptors, res_query() fails (exit %d); expected: an answer\n", fds, WEXITSTATUS (st));
    }
  kill (n.pid, 9); rm_conf ();
}
