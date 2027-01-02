/* fchdir() uses the name that the directory had when it was opened */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
int main (void)
{
  struct stat a, b; int r, fd;
  setvbuf (stdout, NULL, _IONBF, 0);
  mkdir ("/tmp/fr", 0755); chdir ("/tmp/fr"); rmdir ("moved"); mkdir ("dir", 0755);
  fd = open ("dir", O_RDONLY | O_DIRECTORY); fstat (fd, &a);
  if (rename ("dir", "moved")) perror ("rename");
  errno = 0; r = fchdir (fd); printf ("   after rename(): fchdir: %d, %s\n", r, strerror (errno));
  chdir ("/tmp/fr"); mkdir ("dir", 0755); errno = 0; r = fchdir (fd); stat (".", &b);
  printf ("   after another mkdir(): fchdir: %d, in %s, inode %llx, opened %llx\n", r, getcwd (NULL, 0), (long long) b.st_ino, (long long) a.st_ino);
  puts (a.st_ino != b.st_ino ? "BUG: fchdir() goes to another directory than the opened one, expected .../moved" : "ok");
  return 0;
}
