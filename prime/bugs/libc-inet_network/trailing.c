/* inet_network() ignores everything after the first white space. */
#include <arpa/inet.h>
#include <stdio.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static const char *const bad[] = { "10 foo", "1.2.3.4 garbage", "10 .1" };
  for (int i = 0; i < 3; i++)
    {
      in_addr_t a = inet_network (bad[i]);
      printf ("%s: inet_network(\"%s\") returned 0x%08x, expected 0xffffffff\n",
	      a == INADDR_NONE ? "ok" : "BUG", bad[i], a);
    }
}
