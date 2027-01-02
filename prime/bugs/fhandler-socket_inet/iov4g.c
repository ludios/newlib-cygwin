/* recvmsg() on a socket with a buffer of exactly 4 GiB */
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
  struct msghdr msg = { .msg_iov = &io, .msg_iovlen = 1 };
  alarm (20);
  ssize_t n = recvmsg (p[1], &msg, 0);
  printf ("%s: recvmsg() = %zd, expected 5 (0 means EOF) %s\n", n == 5 ? "ok" : "BUG", n, n < 0 ? strerror (errno) : "");
}
