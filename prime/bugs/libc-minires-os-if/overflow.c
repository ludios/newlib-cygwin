/* res_query() with a small buffer must not write behind it. This needs no DNS server. */
#include <stdio.h>
#include <string.h>
#include <netinet/in.h>
#include <arpa/nameser.h>
#include <resolv.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  res_init ();
  for (int size = 12; size <= 27; size++)
    {
      unsigned char b[600]; int behind = 0;
      memset (b, 0xaa, sizeof b);
      int r = res_query ("localhost", ns_c_in, ns_t_a, b, size);
      for (int i = size; i < sizeof b; i++) if (b[i] != 0xaa) behind = i - size + 1;
      printf ("%s: res_query() with a buffer of %d bytes returned %d and wrote %d bytes behind it; expected: 0\n", behind ? "BUG" : "ok", size, r, behind);
    }
}
