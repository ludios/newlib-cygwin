/* readv() and writev() on a socket with a buffer of exactly 4 GiB */
#include "net.h"
#include <sys/mman.h>
int main (void)
{
  int p[2];
  size_t size = 4UL << 30;
  INIT;
  char *b = mmap (NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
  if (b == MAP_FAILED) die ("mmap");
  b[0] = b[size - 1] = 0;
  tcp_pair (p);
  send (p[0], "hello", 5, 0);
  struct iovec io = { b, size };
  alarm (20);
  ssize_t n = readv (p[1], &io, 1);
  printf ("%s: readv() = %zd, expected 5 (0 means EOF) %s\n", n == 5 ? "ok" : "BUG", n, n < 0 ? strerror (errno) : "");
  fcntl (p[0], F_SETFL, O_NONBLOCK);
  n = writev (p[0], &io, 1);
  printf ("%s: writev() = %zd, expected > 0 %s\n", n > 0 ? "ok" : "BUG", n, n < 0 ? strerror (errno) : "");
}
