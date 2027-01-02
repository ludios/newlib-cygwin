/* mount() with MOUNT_BIND returns 1 and leaves errno alone if it fails. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <sys/mount.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  errno = 0;
  int r = mount ("/proc/nosuchfile", "/mnt", MOUNT_BIND);
  printf ("%s mount (/proc/nosuchfile, /mnt, MOUNT_BIND) = %d, errno %d (%s), expected -1, ENOENT\n",
          r == -1 && errno ? "ok" : "BUG", r, errno, strerror (errno));
  return 0;
}
