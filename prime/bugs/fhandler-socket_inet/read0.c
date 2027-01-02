/* read() of 0 bytes on a socket with nothing to read, and on a UDP socket */
#include "net.h"
static void alarmed (int s) { }
int main (void)
{
  struct sockaddr_in a;
  char data[10];
  int p[2];
  struct sigaction sa = { .sa_handler = alarmed };
  INIT;
  sigaction (SIGALRM, &sa, NULL);
  tcp_pair (p);
  alarm (3);
  ssize_t n = read (p[0], data, 0);
  printf ("%s: read() of 0 bytes = %zd, %s; expected 0 at once\n", n ? "BUG" : "ok", n, n < 0 ? strerror (errno) : "");
  alarm (0);
  int r = server (SOCK_DGRAM, &a), s = socket (AF_INET, SOCK_DGRAM, 0);
  sendto (s, "hello", 5, 0, (struct sockaddr *) &a, sizeof a);
  read (r, data, 0);
  n = recv (r, data, sizeof data, MSG_DONTWAIT);
  printf ("%s: after read() of 0 bytes, recv() of the datagram = %zd, expected 5\n", n == 5 ? "ok" : "BUG", n);
}
