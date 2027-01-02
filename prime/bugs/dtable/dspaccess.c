/* While a process has /dev/dsp open, access ("/dev/dsp") fails with ENOENT there */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/statvfs.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct statvfs v;
  int fd = open ("/dev/dsp", O_WRONLY);
  if (fd < 0) { perror ("/dev/dsp"); return 1; }
  errno = 0;
  int r = access ("/dev/dsp", W_OK);
  printf ("%s: with /dev/dsp open, access (\"/dev/dsp\", W_OK) returns %d (%s), expected 0\n", r ? "BUG" : "ok", r, strerror (errno));
  errno = 0;
  r = statvfs ("/dev/dsp", &v);
  printf ("%s: statvfs () returns %d (%s), expected 0\n", r ? "BUG" : "ok", r, strerror (errno));
  char link[100], b[300];
  sprintf (link, "/proc/self/fd/%d", fd);
  int n = readlink (link, b, sizeof b - 1); b[n < 0 ? 0 : n] = 0;
  printf ("%s: %s is a link to '%s', expected '/dev/dsp'\n", strcmp (b, "/dev/dsp") ? "BUG" : "ok", link, b);
  return 0;
}
