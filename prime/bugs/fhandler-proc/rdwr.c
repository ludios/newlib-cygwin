/* open() of virtual directories and files of /proc with O_RDWR.  */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>

static void
test (const char *name, int want, const char *wanted)
{
  errno = 0;
  int fd = open (name, O_RDWR), err = errno;
  if (fd < 0)
    printf ("%s: open (\"%s\", O_RDWR) fails with %s, expected %s\n", err == want ? "ok" : "BUG", name, strerror (err), wanted);
  else
    printf ("BUG: open (\"%s\", O_RDWR) succeeds, expected %s; write() then fails with %s\n", name, wanted,
	    write (fd, "x", 1) < 0 ? strerror (errno) : "nothing");
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  test ("/proc", EISDIR, "EISDIR");
#ifdef __CYGWIN__
  test ("/proc/meminfo", EROFS, "EROFS, as with O_WRONLY");
  test ("/proc/registry", EISDIR, "EISDIR");
  test ("/cygdrive", EISDIR, "EISDIR");
  test ("/dev/disk", EISDIR, "EISDIR");
  test ("//", EISDIR, "EISDIR");
#else
  test ("/proc/meminfo", EACCES, "EACCES");
#endif
  test ("/proc/self", EISDIR, "EISDIR");
  test ("/proc/self/fd", EISDIR, "EISDIR");
  test ("/proc/net", EISDIR, "EISDIR");
  test ("/proc/sysvipc", EISDIR, "EISDIR");
  test ("/dev", EISDIR, "EISDIR");
}
