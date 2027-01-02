/* Several threads call res_query() at the same time. Linux: res_query(3) is MT-safe, as _res is thread-local. */
#include "dns.h"
#include <pthread.h>
#include <sys/stat.h>
static pthread_barrier_t b;
static int fail, wrong;
static struct ns n;

/* 1. The first lookups of a program, in the default configuration: Windows' resolver */
static void *first (void *v)
{
  unsigned char a[512];
  pthread_barrier_wait (&b);
  if (res_query ("www.cygwin.com", 1, 1, a, sizeof a) < 0) __sync_fetch_and_add (&fail, 1);
  return 0;
}
static void lookups (void *f (void *))
{
  pthread_t id[4];
  pthread_barrier_init (&b, 0, 4);
  for (long i = 0; i < 4; i++) pthread_create (&id[i], 0, f, (void *) i);
  for (int i = 0; i < 4; i++) pthread_join (id[i], 0);
}
static void child (void)
{
  struct stat st;
  dup2 (open ("/dev/null", O_RDONLY), 0);
  lookups (first);
  _exit (fail | (fstat (0, &st) || !S_ISCHR (st.st_mode) ? 16 : 0));
}

/* 2. With /etc/resolv.conf: each thread asks 20 times for another name, and gets another address */
static int cb (unsigned char *m, int len, int i)
{
  char ip[20]; const char *s = ns_name (m, len);	/* tN.: answer 1.2.3.N */
  sprintf (ip, "1.2.3.%d", s[1] - '0');
  usleep (2000);
  return ns_answer (m, len, 0, ip);
}
static void *t (void *v)
{
  int k = (long) v; char name[20]; unsigned char a[512];
  sprintf (name, "t%d.example.com", k);
#ifndef __CYGWIN__	/* Here, _res is thread-local, so tell each thread the address of the fake server */
  res_init (); _res.nscount = 1; _res.nsaddr_list[0] = n.a; _res.retrans = 2; _res.retry = 2;
#endif
  for (int i = 0; i < 20; i++)
    {
      int r = res_query (name, 1, 1, a, sizeof a);
      if (r < 0) __sync_fetch_and_add (&fail, 1); else if (a[r - 1] != k) __sync_fetch_and_add (&wrong, 1);
    }
  return 0;
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  rm_conf ();
  int failed = 0, closed = 0;
  for (int i = 0; i < 20; i++)
    {
      int st = run (child, 15), e = WEXITSTATUS (st);
      failed += st && (e & 15); closed += st > 0 && (e & 16);
    }
  printf ("%s: the first lookups of a program, in 4 threads at once: in %d of 20 programs, some failed, and %d lost their stdin; expected: 0 and 0\n",
	  failed || closed ? "BUG" : "ok", failed, closed);
  n = ns_open (); ns_cb = cb; ns_start (&n, ns_loop); use_ns (&n, 1);
  lookups (t);
  printf ("%s: with resolv.conf, 4 threads, each 20 times res_query(): %d of 80 failed, %d got a wrong answer; expected: 0 and 0\n", fail + wrong ? "BUG" : "ok", fail, wrong);
  kill (n.pid, 9); rm_conf ();
}
