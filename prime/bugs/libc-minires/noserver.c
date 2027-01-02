/* res_query() without any name server must fail. */
#include "dns.h"
static void query (void)
{
  unsigned char a[512];
  use_ns (NULL, 0);
  int r = res_query ("www.example.com", 1, 1, a, sizeof a);
  printf ("res_query returned %d\n", r);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int st = run (query, 25);
  if (st < 0) printf ("BUG: res_query() with _res.nscount == 0 hangs; expected: it returns -1\n");
  else if (WIFSIGNALED (st)) printf ("BUG: res_query() with _res.nscount == 0 crashed with signal %d (%s); expected: it returns -1\n", WTERMSIG (st), strsignal (WTERMSIG (st)));
  else if (st) printf ("BUG: res_query() with _res.nscount == 0: the process ended with status %#x; expected: it returns -1\n", st);
  else printf ("ok: res_query() with _res.nscount == 0 returned\n");
  rm_conf ();
}
