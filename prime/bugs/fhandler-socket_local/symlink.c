/* bind() follows a dangling symbolic link. */
#include "u.h"
int main (void)
{
  START (); unlink ("link"); unlink ("target"); symlink ("target", "link"); struct stat st;
  int r = bind_to (socket (AF_UNIX, SOCK_STREAM, 0), "link"), e = errno, made = lstat ("target", &st) == 0;
  printf ("%s: bind() to a dangling symbolic link: %d (%s), it has created the target: %s, expected -1 (%s)\n", r ? "ok" : "BUG", r, err (r ? e : 0), made ? "yes" : "no", strerror (EADDRINUSE));
  unlink ("link"); unlink ("target");
}
