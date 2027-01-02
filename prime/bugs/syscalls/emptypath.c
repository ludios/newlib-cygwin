/* fstatat() and fchownat() with AT_EMPTY_PATH go by the name of the descriptor, not by the descriptor. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct stat a, b; int p[2], r;
  unlink ("ep.1"); unlink ("ep.2"); unlink ("ep.link");
  int fd = open ("ep.1", O_CREAT | O_RDWR, 0644);
  rename ("ep.1", "ep.2");
  close (open ("ep.1", O_CREAT | O_RDWR, 0644));
  fstat (fd, &a);
  r = fstatat (fd, "", &b, AT_EMPTY_PATH);
  printf ("%s: fstatat (fd, \"\", AT_EMPTY_PATH) of a renamed file returned %d and %s file, expected the same as fstat()\n", r || a.st_ino != b.st_ino ? "BUG" : "ok", r, a.st_ino == b.st_ino ? "the same" : "ANOTHER");
  pipe (p);
  r = fstatat (p[0], "", &b, AT_EMPTY_PATH);
  printf ("%s: fstatat (pipe, \"\", AT_EMPTY_PATH) returned %d, %s, expected 0\n", r ? "BUG" : "ok", r, r ? strerror (errno) : "no error");
  symlink ("ep.1", "ep.link");
  fd = open ("ep.link", O_PATH | O_NOFOLLOW);
  r = fstatat (fd, "", &b, AT_EMPTY_PATH);
  printf ("%s: fstatat (symlink opened with O_PATH | O_NOFOLLOW, \"\", AT_EMPTY_PATH) returned %s, expected the symlink\n", r || !S_ISLNK (b.st_mode) ? "BUG" : "ok", S_ISLNK (b.st_mode) ? "the symlink" : "its target");
  unlink ("ep.1"); unlink ("ep.2"); unlink ("ep.link");
  return 0;
}
