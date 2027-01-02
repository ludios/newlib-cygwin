/* getsockopt(IPV6_V6ONLY) on a UDP socket */
#include "net.h"
int main (void)
{
  int off = 0, v = 0x55555555;
  socklen_t len = sizeof v;
  INIT;
  int s = socket (AF_INET6, SOCK_DGRAM, 0);
  setsockopt (s, IPPROTO_IPV6, IPV6_V6ONLY, &off, sizeof off);
  getsockopt (s, IPPROTO_IPV6, IPV6_V6ONLY, &v, &len);
  printf ("%s: IPV6_V6ONLY is %#x with a length of %d, expected 0 and 4\n", v || len != 4 ? "BUG" : "ok", v, (int) len);
}
