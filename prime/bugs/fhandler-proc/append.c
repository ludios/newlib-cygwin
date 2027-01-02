/* A file of /proc opened with O_APPEND is read from its beginning.  */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  const char *names[] = { "/proc/meminfo", "/proc/self/stat", "/proc/self/maps", "/proc/net/if_inet6" };
  for (int i = 0; i < 4; i++)
    {
      char buf[10];
      int fd = open (names[i], O_RDONLY | O_APPEND), fd2 = open (names[i], O_RDONLY);
      ssize_t r = read (fd, buf, sizeof buf), r2 = read (fd2, buf, sizeof buf);
      printf ("%s: read() of %s, opened with O_APPEND, returns %zd, expected %zd\n", r == r2 ? "ok" : "BUG", names[i], r, r2);
    }
}
