/* oddread.c: read() with an odd size converts the wrong bytes of AFMT_U16_LE,
   AFMT_S16_BE and AFMT_U16_BE.  Records silence, which is about 0x8000 as
   AFMT_U16_LE, so each second byte must be near 0x80. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/soundcard.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int step = 1; step <= 4; step++)
    {
      unsigned char b[24];
      int fd = open ("/dev/dsp", O_RDONLY), format = AFMT_U16_LE, wrong = 0, n = 0;
      if (ioctl (fd, SNDCTL_DSP_SETFMT, &format) || format != AFMT_U16_LE)
	return 1;
      while (n < sizeof b)
	n += read (fd, b + n, n + step < sizeof b ? step : sizeof b - n);
      close (fd);
      for (int i = 0; i < sizeof b; i += 2)
	wrong += abs ((b[i] | b[i + 1] << 8) - 0x8000) > 0x1000;
      printf ("%s: reading %d bytes at a time: %d of 12 samples are wrong, expected 0:", wrong ? "BUG" : "ok", step, wrong);
      for (int i = 0; i < sizeof b; i++)
	printf ("%s%02x", i % 2 ? "" : " ", b[i]);
      printf ("\n");
    }
  return 0;
}
