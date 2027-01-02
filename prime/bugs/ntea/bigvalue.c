/* setxattr() doesn't check for more than 64 KB. */
#include "xa.h"
int main (void)
{
  start ();
  char *v = malloc (100000); memset (v, 'x', 100000);
  setxattr ("f", "user.a", "old", 3, 0);
  errno = 0; int r1 = setxattr ("f", "user.a", v, 65536, 0), e1 = errno;
  errno = 0; long g1 = getxattr ("f", "user.a", NULL, 0); int ge1 = errno;
  setxattr ("f", "user.a", "old", 3, 0);
  errno = 0; int r2 = setxattr ("f", "user.a", v, 100000, 0), e2 = errno;
  long g2 = getxattr ("f", "user.a", NULL, 0);
  setxattr ("f", "user.a", "old", 3, 0);
  int st; fflush (stdout);
  if (!fork ()) _exit (setxattr ("f", "user.a", v, (size_t) -1, 0) == 0);
  wait (&st);
  if (r1 == 0 || r2 == 0 || st)
    printf ("BUG: 65536 bytes: %s, then getxattr() = %ld (%s); 100000 bytes: %s, then getxattr() = %ld; (size_t) -1 bytes: %s; expected an error, and the old value (3 bytes)\n",
	    err (r1, e1), g1, err (g1, ge1), err (r2, e2), g2, WIFSIGNALED (st) ? strsignal (WTERMSIG (st)) : "no crash");
  else
    printf ("ok: 65536 bytes: %s, 100000 bytes: %s\n", strerror (e1), strerror (e2));
}
