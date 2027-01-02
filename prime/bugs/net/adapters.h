/* To test functions about network adapters without changing the settings of Windows,
   this replaces GetAdaptersAddresses () in this process only, by one that reports an
   Ethernet adapter with 10.0.0.1/24, 10.0.0.2/24 and fd00:1:2::1/48, and a PPP adapter
   (as of a VPN) with fd00:3:4::1/64. */
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <stdio.h>
#include <errno.h>
#include "hook.h"

/* Cygwin's headers don't go together with <winsock2.h>. */
struct ifaddrs { struct ifaddrs *ifa_next; char *ifa_name; unsigned ifa_flags; struct sockaddr *ifa_addr, *ifa_netmask, *ifa_dstaddr; };
int getifaddrs (struct ifaddrs **);
unsigned if_nametoindex (const char *);
const char *cygwin_inet_ntop (int, const void *, char *, int) __asm__ ("inet_ntop");

static const char *text (struct sockaddr *sa, char *buf)
{
  return cygwin_inet_ntop (sa->sa_family, sa->sa_family == AF_INET6 ? (void *) &((struct sockaddr_in6 *) sa)->sin6_addr
			   : &((struct sockaddr_in *) sa)->sin_addr, buf, 50);
}
static ULONG WINAPI fake (ULONG family, ULONG flags, void *reserved, IP_ADAPTER_ADDRESSES *p, ULONG *size)
{
  struct all { IP_ADAPTER_ADDRESSES a[2]; IP_ADAPTER_UNICAST_ADDRESS u[4]; struct sockaddr_in s4[2]; struct sockaddr_in6 s6[2];} *x = (void *) p;
  static const unsigned char six[2][16] = {"\xfd\0\0\1\0\2\0\0\0\0\0\0\0\0\0\1", "\xfd\0\0\3\0\4\0\0\0\0\0\0\0\0\0\1"};
  if (*size < sizeof *x)
    {
      *size = sizeof *x; return ERROR_BUFFER_OVERFLOW;
    }
  memset (x, 0, sizeof *x);
  for (int i = 0; i < 2; i++)
    {
      x->a[i].AdapterName = i ? "{00000000-0000-0000-0000-000000000006}" : "{00000000-0000-0000-0000-000000000005}";
      x->a[i].FriendlyName = L"test"; x->a[i].IfIndex = x->a[i].Ipv6IfIndex = 5 + i;
      x->a[i].IfType = i ? IF_TYPE_PPP : IF_TYPE_ETHERNET_CSMACD; x->a[i].OperStatus = IfOperStatusUp;
      x->a[i].FirstUnicastAddress = x->u + 3 * i;
      x->s4[i].sin_family = AF_INET; x->s4[i].sin_addr.s_addr = htonl (0x0a000001 + i);
      x->u[i].Address.lpSockaddr = (void *) &x->s4[i]; x->u[i].OnLinkPrefixLength = 24; x->u[i].Next = x->u + i + 1;
      x->s6[i].sin6_family = AF_INET6; memcpy (&x->s6[i].sin6_addr, six[i], 16);
      x->u[2 + i].Address.lpSockaddr = (void *) &x->s6[i]; x->u[2 + i].OnLinkPrefixLength = i ? 64 : 48;
    }
  x->a[0].Next = x->a + 1;
  return ERROR_SUCCESS;
}
static struct ifaddrs *fake_adapters ()
{
  struct ifaddrs *i;
  setvbuf (stdout, NULL, _IONBF, 0);
  hook ("iphlpapi.dll", "GetAdaptersAddresses", fake);
  if (getifaddrs (&i))
    printf ("getifaddrs: errno %d\n", errno);
  return i;
}
