/* FS_IOC_SETFLAGS with FS_COMPR_FL on a descriptor opened with O_RDWR */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/ioctl.h>
#include <cygwin/fs.h>
int
main (void)
{
  int res[2], err[2], mode[2] = { O_RDONLY, O_RDWR };
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int i = 0; i < 2; i++)
    {
      close (open ("comp", O_CREAT | O_RDWR | O_TRUNC, 0600));
      int fd = open ("comp", mode[i]);
      __uint64_t flags = 0;
      ioctl (fd, FS_IOC_GETFLAGS, &flags);
      flags |= FS_COMPR_FL;
      errno = 0;
      res[i] = ioctl (fd, FS_IOC_SETFLAGS, &flags);
      err[i] = errno;
      close (fd);
      unlink ("comp");
    }
  printf ("%s: setting FS_COMPR_FL with O_RDONLY = %d, with O_RDWR = %d (%s); expected 0 both times\n",
	  res[0] || res[1] ? "BUG" : "ok", res[0], res[1], strerror (err[1]));
  return 0;
}
