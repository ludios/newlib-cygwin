/* forkspace.c: GETOSPACE and GETISPACE in a child forget SETFRAGMENT. */
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <sys/soundcard.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("/dev/dsp", O_WRONLY), fragment = 2 << 16 | 13;
  audio_buf_info a, b, c;
  ioctl (fd, SNDCTL_DSP_SETFRAGMENT, &fragment);
  write (fd, &a, 4);
  ioctl (fd, SNDCTL_DSP_GETOSPACE, &a);
  if (fork () == 0)
    {
      ioctl (fd, SNDCTL_DSP_GETOSPACE, &b);
      write (fd, &a, 4);
      ioctl (fd, SNDCTL_DSP_GETOSPACE, &c);
      printf ("%s: GETOSPACE tells %d * %d in the parent, %d * %d in the child, and %d * %d after write() there\n",
	      a.fragsize != b.fragsize ? "BUG" : "ok", a.fragstotal, a.fragsize, b.fragstotal, b.fragsize, c.fragstotal, c.fragsize);
      _exit (0);
    }
  wait (NULL);
  return 0;
}
