/* res_search() of a host without its domain, with "search corp.example" and ndots:1 */
#include "dns.h"
static int rcode;	/* of the answer for the name without the domain */
static int cb (unsigned char *m, int len, int i)
{
  if (strstr (ns_name (m, len), ".corp.example.")) return ns_answer (m, len, 0, "1.2.3.4");
  return ns_answer (m, len, rcode, NULL);
}
static void check (const char *host, const char *what, int rc)
{
  struct ns n = ns_open (); unsigned char a[512];
  rcode = rc; ns_cb = cb; ns_start (&n, ns_loop); use_ns (&n, 1);
  _res.dnsrch[0] = strcpy (_res.defdname, "corp.example"); _res.dnsrch[1] = NULL;
  int r = res_search (host, 1, 1, a, sizeof a);
  printf ("%s: \"%s.corp.example\" exists, and \"%s\" %s: res_search(\"%s\") returned %d (h_errno %d); expected: the answer for \"%s.corp.example\"\n",
	  r > 0 ? "ok" : "BUG", host, host, what, host, r, h_errno, host);
  kill (n.pid, 9); waitpid (n.pid, NULL, 0); rm_conf ();
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  check ("printer", "doesn't exist", NXDOMAIN);
  check ("dev", "is a top-level domain without an address", 0);
  check ("printer", "gives SERVFAIL", SERVFAIL);
}
