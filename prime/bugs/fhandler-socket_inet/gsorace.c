/* One thread uses sendmsg() with UDP_SEGMENT, another one sends datagrams of
   3000 bytes with the same socket, which must not be split. */
#include "net.h"
#include <netinet/udp.h>
#ifndef UDP_SEGMENT
#define UDP_SEGMENT 103
#endif
#ifndef SOL_UDP
#define SOL_UDP 17
#endif
static struct sockaddr_in a, b;
static int s;
static volatile int stop, errors, good;
static void *segments (void *x)
{
  char data[4000] = { 1 }, c[CMSG_SPACE (2)] = { 0 };
  while (!stop)
    {
      struct iovec io = { data, sizeof data };
      struct msghdr m = { .msg_name = &b, .msg_namelen = sizeof b, .msg_iov = &io, .msg_iovlen = 1, .msg_control = c, .msg_controllen = sizeof c };
      struct cmsghdr *h = CMSG_FIRSTHDR (&m);
      h->cmsg_level = SOL_UDP; h->cmsg_type = UDP_SEGMENT; h->cmsg_len = CMSG_LEN (2);
      *(unsigned short *) CMSG_DATA (h) = 1000;
      if (sendmsg (s, &m, 0) < 0) errors++; else good++;
    }
  return NULL;
}
int main (void)
{
  pthread_t t;
  int split = 0, whole = 0;
  char data[3000] = { 0 }, buf[4000];
  INIT;
  int r = server (SOCK_DGRAM, &a);
  server (SOCK_DGRAM, &b);	/* Nobody reads from it. */
  s = socket (AF_INET, SOCK_DGRAM, 0);
  struct timeval tv = { 1 };
  setsockopt (r, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
  sendto (s, data, 1, 0, (struct sockaddr *) &a, sizeof a);
  recv (r, buf, sizeof buf, 0);
  pthread_create (&t, NULL, segments, NULL);
  for (int i = 0; i < 2000; i++)
    {
      sendto (s, data, sizeof data, 0, (struct sockaddr *) &a, sizeof a);
      for (ssize_t n, sum = 0; sum < 3000 && (n = recv (r, buf, sizeof buf, 0)) > 0; sum += n)
	if (n == 3000) whole++; else split++;
    }
  stop = 1; printf ("sendmsg: %d ok, %d failed\n", good, errors);
  pthread_join (t, NULL);
  int size = -1; socklen_t len = sizeof size;
  if (getsockopt (s, SOL_UDP, UDP_SEGMENT, &size, &len)) perror ("getsockopt");
  printf ("%s: %d datagrams of 3000 bytes arrived whole, %d pieces of others, expected 2000 and 0; UDP_SEGMENT is %d\n",
	  split || size ? "BUG" : "ok", whole, split, size);
}
