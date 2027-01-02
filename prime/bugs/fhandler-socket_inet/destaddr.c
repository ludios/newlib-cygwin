/* send() on a UDP socket that has no peer */
#include "net.h"
int main (void)
{
  INIT;
  int s = socket (AF_INET, SOCK_DGRAM, 0);
  ssize_t n = send (s, "x", 1, 0);
  printf ("%s: send() = %zd, %s; expected EDESTADDRREQ\n", errno == EDESTADDRREQ ? "ok" : "BUG", n, strerror (errno));
}
