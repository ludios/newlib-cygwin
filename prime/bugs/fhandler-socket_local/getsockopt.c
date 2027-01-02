/* getsockopt() writes 4 bytes, whatever the length of the buffer is. */
#include "u.h"
int main (void)
{
  START ();
  struct { int opt; const char *name; } o[] = { { SO_TYPE, "SO_TYPE" }, { SO_LINGER, "SO_LINGER" }, { SO_KEEPALIVE, "SO_KEEPALIVE" } };
  int s = socket (AF_UNIX, SOCK_STREAM, 0);
  for (int i = 0; i < 3; i++)
    {
      unsigned char b[16]; memset (b, 0xaa, sizeof b); socklen_t l = 1; int over = 0;
      int r = getsockopt (s, SOL_SOCKET, o[i].opt, b, &l); for (int j = 1; j < 16; j++) over += b[j] != 0xaa;
      printf ("%s: getsockopt (%s) with a length of 1: %d, length is now %d, %d bytes behind the buffer changed, expected 0\n", over ? "BUG" : "ok", o[i].name, r, l, over);
    }
}
