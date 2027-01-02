/* getsockopt() with a buffer of 1 byte must not write 4 */
#include "net.h"
int main (void)
{
  struct { char *name; int level, option; } o[] = { { "SO_TYPE", SOL_SOCKET, SO_TYPE }, { "SO_KEEPALIVE", SOL_SOCKET, SO_KEEPALIVE },
    { "SO_OOBINLINE", SOL_SOCKET, SO_OOBINLINE }, { "TCP_NODELAY", IPPROTO_TCP, TCP_NODELAY } };
  INIT;
  int s = socket (AF_INET, SOCK_STREAM, 0);
  for (int i = 0; i < 4; i++)
    {
      unsigned char v[4] = { 0xaa, 0xaa, 0xaa, 0xaa };
      socklen_t len = 1;
      int n = getsockopt (s, o[i].level, o[i].option, v, &len);
      printf ("%s: %s = %d, length %d, the bytes behind the buffer are %02x %02x %02x, expected aa aa aa\n", v[1] != 0xaa ? "BUG" : "ok", o[i].name, n, (int) len, v[1], v[2], v[3]);
    }
}
