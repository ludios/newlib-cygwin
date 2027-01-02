/* sendmsg() with the control messages IP_PKTINFO and UDP_SEGMENT, in this order */
#include "net.h"
#include <netinet/udp.h>
#ifndef UDP_SEGMENT
#define UDP_SEGMENT 103
#endif
#ifndef SOL_UDP
#define SOL_UDP 17
#endif
int main (void)
{
  struct sockaddr_in a;
  char data[3000] = { 0 }, c[CMSG_SPACE (sizeof (struct in_pktinfo)) + CMSG_SPACE (2)] = { 0 };
  struct iovec io = { data, sizeof data };
  struct msghdr m = { .msg_iov = &io, .msg_iovlen = 1, .msg_control = c, .msg_controllen = sizeof c };
  INIT;
  int r = server (SOCK_DGRAM, &a), s = socket (AF_INET, SOCK_DGRAM, 0);
  m.msg_name = &a; m.msg_namelen = sizeof a;
  struct cmsghdr *h = CMSG_FIRSTHDR (&m);
  h->cmsg_level = IPPROTO_IP; h->cmsg_type = IP_PKTINFO;
  h->cmsg_len = CMSG_LEN (sizeof (struct in_pktinfo));
  struct in_pktinfo pi = { .ipi_addr.s_addr = htonl (INADDR_LOOPBACK) };
  memcpy (CMSG_DATA (h), &pi, sizeof pi);
  h = CMSG_NXTHDR (&m, h);
  h->cmsg_level = SOL_UDP; h->cmsg_type = UDP_SEGMENT; h->cmsg_len = CMSG_LEN (2);
  *(unsigned short *) CMSG_DATA (h) = 1000;
  ssize_t n = sendmsg (s, &m, 0);
  printf ("sendmsg = %zd %s\n", n, n < 0 ? strerror (errno) : "");
  int size = -1; socklen_t len = sizeof size;
  getsockopt (s, SOL_UDP, UDP_SEGMENT, &size, &len);
  printf ("UDP_SEGMENT of the socket is now %d\n", size);
  char b[4000];
  while (n > 0 && recv (r, b, sizeof b, MSG_DONTWAIT) > 0) ;
  ssize_t k = sendto (s, data, 2500, 0, (struct sockaddr *) &a, sizeof a);
  struct timeval tv = { 2 };
  setsockopt (r, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
  ssize_t g = recv (r, b, sizeof b, 0);
  printf ("a plain sendto of 2500 (= %zd) arrives as a datagram of %zd\n", k, g);
  printf ("%s: sendmsg() returned %zd, expected 3000; the next datagram has %zd bytes, expected 2500\n",
	  n == 3000 && g == 2500 ? "ok" : "BUG", n, g);
}
