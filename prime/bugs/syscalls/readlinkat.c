/* readlinkat() with a descriptor that isn't a directory and a path that isn't empty. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char b[100];
  close (open ("rl.file", O_CREAT | O_RDWR, 0644)); symlink ("target", "rl.link");
  int fd = open ("rl.file", O_RDONLY), lfd = open ("rl.link", O_PATH | O_NOFOLLOW);
  errno = 0; int r = readlinkat (fd, "x", b, 99), e = errno;
  printf ("%s: readlinkat (regular file, \"x\") returned %d, %s, ", r == -1 && e == ENOTDIR ? "ok" : "BUG", r, strerror (e)); printf ("expected -1, %s\n", strerror (ENOTDIR));
  errno = 0; r = readlinkat (lfd, "nonexistent", b, 99), e = errno; if (r >= 0) b[r] = 0;
  printf ("%s: readlinkat (symlink, \"nonexistent\") returned %d, %s, ", r == -1 && e == ENOTDIR ? "ok" : "BUG", r, r >= 0 ? b : strerror (e)); printf ("expected -1, %s\n", strerror (ENOTDIR));
  unlink ("rl.file"); unlink ("rl.link");
  return 0;
}
