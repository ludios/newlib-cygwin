/* After SO_SNDBUF was set to 0, write() never returns. */
#include "u.h"
static int f (void) { int p[2], zero = 0; socketpair (AF_UNIX, SOCK_STREAM, 0, p); int r = setsockopt (p[0], SOL_SOCKET, SO_SNDBUF, &zero, sizeof zero); printf ("setsockopt (SO_SNDBUF, 0) = %d\n", r); return write (p[0], "x", 1) == 1 ? 0 : 1; }
int main (void) { START (); int r = timed (f, 3000); printf ("%s: write() %s, expected 1\n", r ? "BUG" : "ok", r ? "loops for ever" : "returns 1"); }
