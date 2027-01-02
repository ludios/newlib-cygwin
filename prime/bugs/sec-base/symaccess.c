/* faccessat() with AT_SYMLINK_NOFOLLOW fails for each symlink. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>

int main (void)
{
  struct stat st;
  setvbuf (stdout, NULL, _IONBF, 0);
  unlink ("symaccess.l");
  symlink ("/", "symaccess.l");
  lstat ("symaccess.l", &st);
  errno = 0;
  int r = faccessat (AT_FDCWD, "symaccess.l", R_OK, AT_SYMLINK_NOFOLLOW);
  printf ("%s: faccessat (symlink with mode %o, R_OK, AT_SYMLINK_NOFOLLOW) returned %d (%s), expected 0\n", r ? "BUG" : "ok", st.st_mode, r, strerror (errno));
  unlink ("symaccess.l");
  return 0;
}
