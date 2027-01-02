/* lseek() on a device that was opened below /proc/sys.  */
#include "nt.h"

static void
test (const char *name)
{
  int fd = open (name, O_RDONLY);
  if (fd < 0)
    {
      printf ("%s: open: %s\n", name, strerror (errno));
      return;
    }
  errno = 0;
  off_t r = lseek (fd, 0, SEEK_SET);
  printf ("%s: lseek (fd, 0, SEEK_SET) on %s returns %lld, errno %d, expected 0, or -1 with an errno\n",
	  r || (r < 0 && !errno) ? "BUG" : "ok", name, (long long) r, errno);
  errno = 0;
  FILE *f = fdopen (fd, "r");
  r = fseek (f, 0, SEEK_SET);
  printf ("   fseek() returns %lld, errno %d\n", (long long) r, errno);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  test ("/dev/null");
  test ("/proc/sys/Device/Null");
  test ("/proc/sys/Device/Beep");
  test ("/proc/sys/Device");
  test ("/tmp");
}
