/* close() of a descriptor of /proc/registry fails. */
#include "reg.h"
int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("/proc/registry", O_RDONLY);
  if (fd < 0) { perror ("open"); return 2; }
  errno = 0; int r = close (fd);
  printf ("%s: close() returned %d (%s), expected 0\n", r ? "BUG" : "ok", r, r ? strerror (errno) : "");
  return 0;
}
