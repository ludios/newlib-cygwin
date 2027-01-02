/* open() of a queue's file fails with EINVAL with O_NOFOLLOW, as grep -r and tar use it. */
#include "common.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static const struct { const char *name; int flag; } f[] = {
    { "O_NOFOLLOW", O_NOFOLLOW }, { "O_APPEND", O_APPEND }, { "O_NOATIME", O_NOATIME }, { "O_SYNC", O_SYNC } };
  make ("/flags", 4, 64, 0);
  for (int i = 0; i < 4; i++)
    {
      errno = 0;
      int fd = open ("/dev/mqueue/flags", O_RDONLY | f[i].flag);
      printf ("%s: open() with %s: %d, %s, expected success\n", fd < 0 ? "BUG" : "ok", f[i].name, fd, strerror (errno));
    }
  mq_unlink ("/flags");
}
