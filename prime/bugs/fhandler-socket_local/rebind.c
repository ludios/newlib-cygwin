/* After bind() has failed, the socket can't be bound to another name. */
#include "u.h"
int main (void)
{
  START (); int fd = socket (AF_UNIX, SOCK_STREAM, 0); unlink ("other");
  int r1 = bind_to (fd, "missing/x"), e1 = errno, r2 = bind_to (fd, "other"), e2 = errno;
  printf ("%s: bind() in a missing directory: %d (%s), then elsewhere: %d (%s), expected 0\n", r2 ? "BUG" : "ok", r1, err (r1 ? e1 : 0), r2, err (r2 ? e2 : 0)); unlink ("other");
}
