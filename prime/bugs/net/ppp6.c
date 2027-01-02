/* getifaddrs (): the ifa_dstaddr of an IPv6 address of a PPP adapter, such as a VPN,
   points to an empty struct whose sa_family is 0. */
#include "adapters.h"
int main ()
{
  for (struct ifaddrs *i = fake_adapters (); i; i = i->ifa_next)
    if (i->ifa_name[36] == '6' && i->ifa_addr->sa_family == AF_INET6)
      printf ("%s: getifaddrs: PPP adapter: sa_family of ifa_addr %d, of ifa_dstaddr %d, expected %d or no ifa_dstaddr\n",
	      !i->ifa_dstaddr || i->ifa_dstaddr->sa_family == AF_INET6 ? "ok" : "BUG", i->ifa_addr->sa_family, i->ifa_dstaddr->sa_family, AF_INET6);
  return 0;
}
