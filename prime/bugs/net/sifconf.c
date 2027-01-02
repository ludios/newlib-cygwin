/* ioctl (SIOCGIFCONF) without a buffer fails, instead of telling the size that it needs, as
   netdevice(7) says. */
#include <stdio.h>
#include <errno.h>
#include <net/if.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
int main ()
{
  struct ifconf c = {0};
  setvbuf (stdout, NULL, _IONBF, 0);
  int s = socket (AF_INET, SOCK_DGRAM, 0), r = ioctl (s, SIOCGIFCONF, &c), e = errno;
  printf ("%s: SIOCGIFCONF with ifc_req NULL = %d, errno %d, ifc_len %d, expected 0 and the size that is needed\n", r || !c.ifc_len ? "BUG" : "ok", r, r ? e : 0, c.ifc_len);
  c.ifc_len = 100000;
  r = ioctl (s, SIOCGIFCONF, &c), e = errno;
  printf ("%s: the same with ifc_len 100000 = %d, errno %d, ifc_len %d, expected the same\n", r || c.ifc_len == 100000 ? "BUG" : "ok", r, r ? e : 0, c.ifc_len);
  return 0;
}
