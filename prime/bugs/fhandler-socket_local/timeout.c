/* accept() ignores SO_RCVTIMEO. */
#include "u.h"
static int f (void) { int s = socket (AF_UNIX, SOCK_STREAM, 0); unlink ("at"); bind_to (s, "at"); listen (s, 5); struct timeval tv = { 0, 300000 }; setsockopt (s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv); return accept (s, 0, 0) == -1 && errno == EAGAIN ? 0 : 1; }
int main (void) { START (); int r = timed (f, 3000); printf ("%s: accept() with SO_RCVTIMEO of 300 ms %s, expected EAGAIN after 300 ms\n", r ? "BUG" : "ok", r ? "still waits after 3 s" : "fails with EAGAIN"); unlink ("at"); }
