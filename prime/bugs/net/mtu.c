/* SIOCGIFMTU says that the loopback interface has an MTU of -1. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
int main ()
{
  struct ifaddrs *i; struct ifreq r;
  setvbuf (stdout, NULL, _IONBF, 0);
  int s = socket (AF_INET, SOCK_DGRAM, 0);
  getifaddrs (&i);
  for (; i; i = i->ifa_next)
    if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET)
      {
	strcpy (r.ifr_name, i->ifa_name);
	int x = ioctl (s, SIOCGIFMTU, &r);
	printf ("%s: SIOCGIFMTU %s%s = %d, MTU %d, expected a positive number\n", x || r.ifr_mtu <= 0 ? "BUG" : "ok", i->ifa_name, i->ifa_flags & IFF_LOOPBACK ? " (loopback)" : "", x, r.ifr_mtu);
      }
  return 0;
}
