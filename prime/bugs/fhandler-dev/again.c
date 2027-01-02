/* Other ways to read /dev a second time: posix_getdents() after lseek(), and
   fdopendir() after fdclosedir(). */
#include <stdio.h>
#include <string.h>
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>
extern int fdclosedir (DIR *);
extern ssize_t posix_getdents (int, void *, size_t, int);
static int count (int fd)
{
  static char buf[65536]; ssize_t n; int c = 0;
  while ((n = posix_getdents (fd, buf, sizeof buf, 0)) > 0) c += n / sizeof (struct dirent);
  return c;
}
static int count_dir (DIR *d) { int c = 0; while (readdir (d)) c++; return c; }
int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("/dev", O_RDONLY);
  int a = count (fd); lseek (fd, 0, SEEK_SET); int b = count (fd);
  printf ("%s: posix_getdents(): %d entries, after lseek (fd, 0, SEEK_SET): %d\n", a == b ? "ok" : "BUG", a, b);
  fd = open ("/dev", O_RDONLY);
  DIR *d = fdopendir (fd); a = count_dir (d); fdclosedir (d); d = fdopendir (fd); b = count_dir (d);
  printf ("%s: fdopendir(): %d entries, after fdclosedir() and fdopendir(): %d\n", a == b ? "ok" : "BUG", a, b);
  fd = open ("/usr", O_RDONLY);
  d = fdopendir (fd); a = count_dir (d); fdclosedir (d); d = fdopendir (fd); b = count_dir (d);
  printf ("(/usr: %d, %d)\n", a, b);
}
