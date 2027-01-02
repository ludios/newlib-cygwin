/* setxattr() doesn't follow symlinks. */
#include "xa.h"
int main (int argc, char **argv)
{
  if (argc == 1) { setenv ("CYGWIN", "winsymlinks:sys", 1); start (); execl ("/proc/self/exe", "follow", "sys", NULL); perror ("exec"); }
  setvbuf (stdout, NULL, _IONBF, 0);
  symlink ("f", "l");
  errno = 0; int r = setxattr ("l", "user.a", "1", 1, 0), e = errno;
  errno = 0; long g = getxattr ("f", "user.a", NULL, 0); int ge = errno;
  printf ("%s: CYGWIN=%s: setxattr() on a symlink: %s, then getxattr() on its target: %s, expected success\n", r || g != 1 ? "BUG" : "ok", getenv ("CYGWIN") ?: "", err (r, e), err (g, ge));
  if (!strcmp (argv[1], "sys")) { unlink ("l"); unsetenv ("CYGWIN"); execl ("/proc/self/exe", "follow", "default", NULL); perror ("exec"); }
}
