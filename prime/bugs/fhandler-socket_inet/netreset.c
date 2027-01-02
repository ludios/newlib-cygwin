/* An ICMP "time to live exceeded" message arrives for a UDP socket that isn't
   connected.  This must not make recvfrom() fail.  Needs ADMIN=1 (raw socket). */
#include "net.h"
static unsigned short sum (const void *p, int n)
{
  const unsigned short *s = p; unsigned t = 0;
  for (; n > 1; n -= 2) t += *s++;
  while (t >> 16) t = (t & 0xffff) + (t >> 16);
  return ~t;
}
int main (int argc, char **argv)
{
  struct sockaddr_in a, to = loopback ();
  struct timeval tv = { 3 };
  char buf[100];
  INIT;
  int type = argc > 1 ? atoi (argv[1]) : 11, code = argc > 2 ? atoi (argv[2]) : 0;
  int u = server (SOCK_DGRAM, &a);
  setsockopt (u, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
  to.sin_port = htons (33434);
  sendto (u, "abcdefgh", 8, 0, (struct sockaddr *) &to, sizeof to);
  int raw = socket (AF_INET, SOCK_RAW, IPPROTO_ICMP);
  if (raw < 0) die ("raw socket");
  unsigned char m[8 + 20 + 16] = { type, code }, *ip = m + 8, *udp = ip + 20;
  ip[0] = 0x45; ip[3] = 36; ip[8] = 1; ip[9] = IPPROTO_UDP;
  memcpy (ip + 12, &a.sin_addr, 4); memcpy (ip + 16, &to.sin_addr, 4);
  *(unsigned short *) (ip + 10) = sum (ip, 20);
  memcpy (udp, &a.sin_port, 2); memcpy (udp + 2, &to.sin_port, 2); udp[5] = 16;
  *(unsigned short *) (m + 2) = sum (m, sizeof m);
  printf ("sent %zd\n", sendto (raw, m, sizeof m, 0, (struct sockaddr *) &a, sizeof a));
  ssize_t n = recvfrom (u, buf, sizeof buf, 0, NULL, NULL);
  int e = errno;
  printf ("%s: recvfrom() = %zd, %s; expected a timeout (EAGAIN)\n", n < 0 && e == EAGAIN ? "ok" : "BUG", n, strerror (e));
}
