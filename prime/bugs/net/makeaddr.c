/* inet_makeaddr () takes int, so that a whole network address of 128.0.0.0 or more, such as
   inet_network () returns, is negative, and is taken for a class A network number. */
#include <stdio.h>
#include <string.h>
#include <arpa/inet.h>
in_addr_t inet_network (const char *);
int main ()
{
  const char *net[] = {"10.1.0.0", "127.0.0.0", "172.16.0.0", "192.168.10.0"}, *want[] = {"10.1.0.12", "127.0.0.12", "172.16.0.12", "192.168.10.12"};
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int i = 0; i < 4; i++)
    {
      const char *got = inet_ntoa (inet_makeaddr (inet_network (net[i]), 12));
      printf ("%s: inet_makeaddr (inet_network (\"%s\"), 12) = %s, expected %s\n", strcmp (got, want[i]) ? "BUG" : "ok", net[i], got, want[i]);
    }
  return 0;
}
