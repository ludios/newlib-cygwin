/* As administrator: access() says that each of R_OK, W_OK and X_OK is allowed,
   but not W_OK and X_OK together. Run with ADMIN=1. On Linux, run as root. */
#include <stdio.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  mkdir ("accesswx.d", 0700); chdir ("accesswx.d"); unlink ("f");
  close (open ("f", O_CREAT | O_RDWR, 0700));
  chmod ("f", 0555);
  if (chown ("f", 197108 /* Administrator */, -1))
    return perror ("can't test: chown"), 1;
  int r = access ("f", R_OK), w = access ("f", W_OK), x = access ("f", X_OK);
  errno = 0;
  int wx = access ("f", W_OK | X_OK), e = errno;
  printf ("%s: file of another user with mode 0555: access() with R_OK: %d, W_OK: %d, X_OK: %d, but W_OK | X_OK: %d (errno %d), expected 0\n", !w && !x && wx ? "BUG" : "ok", r, w, x, wx, e);
  unlink ("f"); chdir (".."); rmdir ("accesswx.d");
  return 0;
}
