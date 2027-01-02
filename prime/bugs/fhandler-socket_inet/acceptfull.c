/* accept() while the descriptor table is full, then again after closing one */
#include "net.h"
#include <sys/resource.h>
int main (void)
{
  struct sockaddr_in a;
  struct rlimit rl;
  int n = 0, last = -1, fd;
  INIT;
  int l = server (SOCK_STREAM, &a), c = socket (AF_INET, SOCK_STREAM, 0);
  rl.rlim_cur = rl.rlim_max = 256;
  setrlimit (RLIMIT_NOFILE, &rl);
  connect (c, (struct sockaddr *) &a, sizeof a);
  while ((fd = dup (0)) >= 0) last = fd, n++;
  printf ("opened %d more: %s\n", n, strerror (errno));
  int r = accept (l, NULL, NULL);
  printf ("accept = %d, %s\n", r, strerror (errno));
  close (last);
  fcntl (l, F_SETFL, O_NONBLOCK);
  r = accept (l, NULL, NULL);
  int e = errno;
  char b;
  ssize_t k = recv (c, &b, 1, MSG_DONTWAIT);
  int e2 = errno;
  printf ("%s: accept() = %d (%s) after closing a descriptor, expected the connection; the client's recv() = %zd (%s)\n",
	  r >= 0 ? "ok" : "BUG", r, r < 0 ? strerror (e) : "", k, k < 0 ? strerror (e2) : "");
}
