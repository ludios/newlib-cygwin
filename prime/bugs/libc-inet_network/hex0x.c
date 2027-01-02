/* inet_network() takes "0x" without any digit after it for 0. */
#include <arpa/inet.h>
#include <stdio.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static const char *const bad[] = { "0x", "1.0X", "0x.1" };
  for (int i = 0; i < 3; i++)
    {
      in_addr_t a = inet_network (bad[i]);
      printf ("%s: inet_network(\"%s\") returned 0x%08x, expected 0xffffffff\n",
	      a == INADDR_NONE ? "ok" : "BUG", bad[i], a);
    }
}
