/* SOUND_MIXER_WRITE_* must store the value that was really set in its argument,
   as the OSS guide says ("Note that this call also returns the new volume in the
   variable passed as an argument") and as Linux does. */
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
  arg = 120 | 120 << 8;
  int r = ioctl (fd, SOUND_MIXER_WRITE_VOLUME, &arg);
  ioctl (fd, SOUND_MIXER_READ_VOLUME, &now);
  printf ("%s: WRITE_VOLUME of 0x7878 = %d, argument is %#x afterwards, real volume %#x, expected 0x6464 for both\n",
	  arg == now ? "ok" : "BUG", r, arg, now);
  ioctl (fd, SOUND_MIXER_WRITE_VOLUME, &orig);

  arg = SOUND_MASK_CD;			/* not in SOUND_MIXER_READ_RECMASK */
  r = ioctl (fd, SOUND_MIXER_WRITE_RECSRC, &arg);
  ioctl (fd, SOUND_MIXER_READ_RECSRC, &now);
  printf ("%s: WRITE_RECSRC of 0x100 = %d, argument is %#x afterwards, real source %#x, expected both to be equal\n",
	  arg == now ? "ok" : "BUG", r, arg, now);
  return 0;
}
