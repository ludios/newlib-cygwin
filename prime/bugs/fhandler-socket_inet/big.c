/* writev() of 4 GiB (1024 * 4 MiB) to a blocking TCP socket */
#include "net.h"
static int p[2];
static volatile unsigned long long got;
static void *reader (void *x)
{
  static char buf[1 << 20];
  ssize_t n;
  while ((n = read (p[1], buf, sizeof buf)) > 0) got += n;
  return NULL;
}
int main (void)
{
  static struct iovec io[1024];
  char *data = calloc (1, 4 << 20);
  pthread_t t;
  INIT;
  tcp_pair (p);
  for (int i = 0; i < 1024; i++) io[i].iov_base = data, io[i].iov_len = 4 << 20;
  pthread_create (&t, NULL, reader, NULL);
  ssize_t n = writev (p[0], io, 1024);
  shutdown (p[0], SHUT_WR);
  pthread_join (t, NULL);
  printf ("%s: writev() of %lld bytes returned %zd, but the peer got %llu\n", n == got ? "ok" : "BUG", 4LL << 30, n, got);
}
