/* A DNS server sends a truncated answer by UDP, then closes the TCP connection without an answer:
   res_query() must fail, or ask again, but not loop forever. */
#include "dns.h"
static void serve (struct ns *n)
{
  unsigned char m[4096]; struct sockaddr_in c;
  struct pollfd p[2] = {{n->udp, POLLIN}, {n->tcp, POLLIN}};
  while (poll (p, 2, -1) > 0)
    {
      if (p[0].revents)
	{
	  socklen_t l = sizeof c; int r = recvfrom (n->udp, m, sizeof m, 0, (void *) &c, &l);
	  r = ns_answer (m, r, 0, NULL); m[2] |= 2;		/* TC: truncated */
	  sendto (n->udp, m, r, 0, (void *) &c, l);
	}
      if (p[1].revents)
	{
	  int fd = accept (n->tcp, NULL, NULL);
	  read (fd, m, 2); read (fd, m, sizeof m);		/* the query */
	  close (fd);
	}
    }
}
static void query (void)
{
  unsigned char a[512];
  int r = res_query ("www.example.com", 1, 1, a, sizeof a);
  printf ("res_query returned %d, h_errno %d\n", r, h_errno);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct ns n = ns_open (); ns_start (&n, serve); use_ns (&n, 1);
  int st = run (query, 15);
  if (st < 0) printf ("BUG: res_query() is still running after 15 s; expected: it returns -1\n");
  else printf (st ? "BUG: res_query() crashed: %x\n" : "ok: res_query() returned\n", st);
  kill (n.pid, 9); rm_conf ();
}
