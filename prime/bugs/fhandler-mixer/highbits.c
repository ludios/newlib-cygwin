/* Only the lower 16 bits of a volume count.  Linux: right = (volume >> 8) & 0xff;
   the OSS guide: "The upper 16 bits are undefined and should be ignored". */
#include <stdio.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/soundcard.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("/dev/mixer", O_RDWR), arg, now = -1, orig = 0x6464;
  if (fd < 0)
    {
      perror ("/dev/mixer");
      return 1;
    }
  ioctl (fd, SOUND_MIXER_READ_VOLUME, &orig);
  arg = 0x10a0a;			/* 10 % left, 10 % right, bit 16 */
  ioctl (fd, SOUND_MIXER_WRITE_VOLUME, &arg);
  ioctl (fd, SOUND_MIXER_READ_VOLUME, &now);
  printf ("%s: after writing 0x10a0a, the volume is %d %% left, %d %% right, expected 10 and 10\n",
	  now == 0x0a0a ? "ok" : "BUG", now & 0xff, now >> 8 & 0xff);
  ioctl (fd, SOUND_MIXER_WRITE_VOLUME, &orig);
  return 0;
}
