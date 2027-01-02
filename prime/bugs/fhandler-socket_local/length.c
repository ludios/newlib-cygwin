/* connect() and sendto() ignore the length of the name.  bind() doesn't accept a name of one character without a NUL. */
#include "u.h"
int main (void)
{
  START (); pid_t pid = echo_server ("name");
  struct sockaddr_un a = un ("nameGARBAGE"); socklen_t l = offsetof (struct sockaddr_un, sun_path) + 4; int r, e;
  r = connect (socket (AF_UNIX, SOCK_STREAM, 0), (void *) &a, l); e = errno;
  printf ("%s: connect() with a length that ends after the name: %d (%s), expected 0\n", r ? "BUG" : "ok", r, err (r ? e : 0));
  char n[109]; memset (n, 'x', 108); n[108] = 0; unlink (n); struct { struct sockaddr_un a; char more[8]; } b; memset (&b, 'z', sizeof b); b.a.sun_family = AF_UNIX; memcpy (b.a.sun_path, n, 108);
  r = bind (socket (AF_UNIX, SOCK_DGRAM, 0), (void *) &b.a, sizeof b.a); int r2 = connect (socket (AF_UNIX, SOCK_DGRAM, 0), (void *) &b.a, sizeof b.a); e = errno;
  printf ("%s: name of 108 characters: bind() %d, then connect() %d (%s), expected 0\n", !r && r2 ? "BUG" : "ok", r, r2, err (r2 ? e : 0));
  a = un ("s"); unlink ("s"); r = bind (socket (AF_UNIX, SOCK_STREAM, 0), (void *) &a, SUN_LEN (&a)); e = errno;
  printf ("%s: bind() to \"s\" with SUN_LEN(): %d (%s), expected 0\n", r ? "BUG" : "ok", r, err (r ? e : 0));
  unlink (n); unlink ("s"); unlink ("name"); kill (pid, SIGKILL);
}
