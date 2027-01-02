/* open() of files and directories below /proc/PID with unusual flags. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>

static void
o (const char *name, int flags, const char *f, int expected)
{
  errno = 0;
  int fd = open (name, flags);
  printf ("%s: open (\"%s\", %s): %s, expected %s\n", errno == expected ? "ok" : "BUG",
	  name, f, strerror (errno), strerror (expected));
  close (fd);
}

int
main ()
{
  char buf[1000];
  setvbuf (stdout, NULL, _IONBF, 0);
  o ("/proc/self/", O_RDWR, "O_RDWR", EISDIR);
  o ("/proc/self/fd", O_RDWR, "O_RDWR", EISDIR);
  o ("/proc/self/fd", O_WRONLY, "O_WRONLY", EISDIR);
  int n = read (open ("/proc/self/stat", O_RDONLY | O_APPEND), buf, sizeof buf);
  printf ("%s: read %d bytes of /proc/self/stat with O_RDONLY | O_APPEND, expected about 150\n", n > 0 ? "ok" : "BUG", n);
}
