/* Two name servers, and one doesn't help: a lookup must then ask the other one. */
#include "dns.h"
static int rcode;
static int cb_bad (unsigned char *m, int len, int i) { return ns_answer (m, len, rcode, NULL); }
static int cb_good (unsigned char *m, int len, int i) { return ns_answer (m, len, 0, "1.2.3.4"); }
static void check (const char *what, int count)
{
  unsigned char a[512]; int good = 0, h = 0, e = 0;
  for (int i = 0; i < count; i++)
    if (res_query ("www.example.com", 1, 1, a, sizeof a) > 0) good++; else { h = h_errno; e = errno; }
  printf ("%s: first server %s, second one works: %d of %d lookups succeeded (h_errno %d, %s); expected %d\n",
	  good == count ? "ok" : "BUG", what, good, count, h, h == -1 ? strerror (e) : "", count);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct ns n[4];
  for (int i = 0; i < 4; i++) n[i] = ns_open ();
  ns_cb = cb_bad; rcode = REFUSED; ns_start (&n[0], ns_loop);
  ns_cb = cb_bad; rcode = SERVFAIL; ns_start (&n[1], ns_loop);
  ns_cb = cb_good; ns_start (&n[2], ns_loop);
  struct ns t[2] = {n[0], n[2]};
  use_ns (t, 2); check ("answers REFUSED", 10);
  t[0] = n[1]; use_ns (t, 2); check ("answers SERVFAIL", 10);
  inet_pton (AF_INET, "240.0.0.1", &t[0].a.sin_addr);
  use_ns (t, 2); check ("is unreachable", 10);
  t[0] = n[3]; use_ns (t, 2); _res.retry = _res.retrans = 1;	/* options attempts:1 timeout:1 */
  check ("is silent (attempts:1)", 4);
  for (int i = 0; i < 3; i++) kill (n[i].pid, 9);
  rm_conf ();
}
