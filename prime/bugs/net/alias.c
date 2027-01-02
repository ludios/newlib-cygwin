/* if_nametoindex () doesn't know the names that getifaddrs () and SIOCGIFCONF return for
   the second and further IPv4 addresses of an adapter, such as {...}:1. On Linux,
   "eth0:1" gives the index of eth0. Also, it doesn't set errno for an unknown name. */
#include "adapters.h"
int main ()
{
  for (struct ifaddrs *i = fake_adapters (); i; i = i->ifa_next)
    {
      unsigned want = i->ifa_name[36] - '0', got = (errno = 0, if_nametoindex (i->ifa_name));
      printf ("%s: if_nametoindex (\"%s\") = %u, errno %d, expected %u\n", got == want ? "ok" : "BUG", i->ifa_name, got, errno, want);
    }
  errno = 0;
  unsigned got = if_nametoindex ("nosuchinterface");
  printf ("%s: if_nametoindex (\"nosuchinterface\") = %u, errno %d, expected 0 and %d (ENODEV)\n", errno == ENODEV ? "ok" : "BUG", got, errno, ENODEV);
  return 0;
}
