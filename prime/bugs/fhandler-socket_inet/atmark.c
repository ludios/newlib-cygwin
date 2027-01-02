/* sockatmark() on a UDP socket must set errno if it fails */
#include "net.h"
int main (void)
{
  INIT;
  int s = socket (AF_INET, SOCK_DGRAM, 0);
  errno = 0;
  int n = sockatmark (s);
  printf ("%s: sockatmark() = %d, errno %d\n", n < 0 && !errno ? "BUG" : "ok", n, errno);
}
