/* ioctlerr.c: if an ioctl() of /dev/dsp fails, it doesn't set errno. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/ioctl.h>
#include <sys/soundcard.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("/dev/dsp", O_WRONLY), n = 6;
  errno = 0;
  int res = ioctl (fd, SNDCTL_DSP_CHANNELS, &n);
  printf ("%s: SNDCTL_DSP_CHANNELS 6 returned %d, errno %d (%s), channels now %d;"
	  " expected 0 as on Linux, or -1 with an errno\n",
	  res == -1 && errno == 0 ? "BUG" : "ok", res, errno, strerror (errno), n);
  errno = 0, n = 0;
  res = ioctl (fd, SNDCTL_DSP_SPEED, &n);
  printf ("%s: SNDCTL_DSP_SPEED 0 returned %d, errno %d (%s)\n",
	  res == -1 && errno == 0 ? "BUG" : "ok", res, errno, strerror (errno));
  return 0;
}
