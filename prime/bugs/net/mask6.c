/* getifaddrs () returns a wrong netmask for an IPv6 address whose prefix length is no
   multiple of 32, because it doesn't convert the last part to network byte order. */
#include "adapters.h"
int main ()
{
  char a[50], m[50];
  for (struct ifaddrs *i = fake_adapters (); i; i = i->ifa_next)
    {
      const char *want = i->ifa_addr->sa_family == AF_INET ? "255.255.255.0" : i->ifa_name[36] == '5' ? "ffff:ffff:ffff::" : "ffff:ffff:ffff:ffff::";
      text (i->ifa_addr, a); text (i->ifa_netmask, m);
      printf ("%s: getifaddrs: address %s, netmask %s, expected %s\n", strcmp (m, want) ? "BUG" : "ok", a, m, want);
    }
  return 0;
}
