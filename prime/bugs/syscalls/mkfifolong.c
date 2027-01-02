/* mkfifo() and mknod() with names that are too long. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <sys/stat.h>
static void test (const char *what, char *path)
{
  errno = 0;
  int r = mkfifo (path, 0600);
  printf ("%s: mkfifo() with %s returned %d, %s, ", r == -1 && errno == ENAMETOOLONG ? "ok" : "BUG", what, r, errno ? strerror (errno) : "errno is unchanged");
  printf ("expected %s\n", strerror (ENAMETOOLONG));
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char p[5001];
  memset (p, 'a', 256); p[256] = 0;
  test ("a name of 256 characters", p);
  for (int i = 0; i < 5000; i++) p[i] = i % 2 ? '/' : '.';
  p[4999] = 'x'; p[5000] = 0;
  test ("a path of 5000 characters", p);
  return 0;
}
