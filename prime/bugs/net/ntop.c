/* inet_ntop () with AF_INET writes one byte too much if the buffer is just one byte too short. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <arpa/inet.h>
int main ()
{
  struct in_addr a = {htonl (0x01020304)}; char b[8];
  setvbuf (stdout, NULL, _IONBF, 0);
  memset (b, '#', sizeof b);
  const char *r = inet_ntop (AF_INET, &a, b, 7);	/* "1.2.3.4" needs 8 */
  printf ("%s: inet_ntop with a size of 7 for 1.2.3.4 returned %s, and %s the 8th byte, expected NULL and ENOSPC\n",
	  r || b[7] != '#' ? "BUG" : "ok", r ? "the buffer" : "NULL", b[7] != '#' ? "changed" : "didn't change");
  return 0;
}
