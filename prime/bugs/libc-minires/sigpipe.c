/* A DNS server sends a truncated answer by UDP, then closes each TCP connection at once, e.g. because of its
   limit for connections: res_query() must fail then, but not end the program with SIGPIPE. */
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
      if (p[1].revents) close (accept (n->tcp, NULL, NULL));
    }
}
static void query (void)
{
  unsigned char a[512];
  res_query ("www.example.com", 1, 1, a, sizeof a);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct ns n = ns_open (); ns_start (&n, serve); use_ns (&n, 1);
  int killed = 0, hung = 0;
  for (int i = 0; i < 60 && !killed; i++)
    {
      int st = run (query, 2);
      if (st < 0) hung++;		/* another bug, see tcpeof.c */
      else if (WIFSIGNALED (st) && WTERMSIG (st) == SIGPIPE) killed++;
    }
  printf ("%s: res_query() ended the program with SIGPIPE (%d time), and hung in %d cases; expected: it returns -1\n", killed ? "BUG" : "ok", killed, hung);
  kill (n.pid, 9); rm_conf ();
}
