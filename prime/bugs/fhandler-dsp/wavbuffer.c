/* wavbuffer.c: after a WAV header, the buffers only hold 1/20 of what they hold
   with the same format set by ioctl(), so the sound has gaps. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>
#include <sys/ioctl.h>
#include <sys/soundcard.h>

static const unsigned char header[44] =
  "RIFF\xff\xff\xff\0WAVEfmt \x10\0\0\0\1\0\2\0\x44\xac\0\0\x10\xb1\2\0\4\0\x10\0"
  "data\xff\xff\xff";
static _Alignas (16) char file[44 + 44100];	/* 250 ms */

static double
now (void)
{
  struct timespec t;
  clock_gettime (CLOCK_MONOTONIC, &t);
  return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

static void
try (int wav)
{
  int fd = open ("/dev/dsp", O_WRONLY), rate = 44100, channels = 2, format = AFMT_S16_LE;
  audio_buf_info info;
  if (!wav)
    {
      ioctl (fd, SNDCTL_DSP_SETFMT, &format);
      ioctl (fd, SNDCTL_DSP_CHANNELS, &channels);
      ioctl (fd, SNDCTL_DSP_SPEED, &rate);
    }
  double t = now ();
  for (int i = 0; i < 8; i++)
    {
      write (fd, file + 44 * !(wav && i == 0), 44100 + 44 * (wav && i == 0));
      usleep (200000);		/* decode the next piece */
    }
  ioctl (fd, SNDCTL_DSP_GETOSPACE, &info);
  ioctl (fd, SNDCTL_DSP_SYNC, 0);
  t = now () - t;
  close (fd);
  int ms = info.fragstotal * info.fragsize * 1000LL / 176400;
  printf ("%s: format set by %s: buffers hold %d * %d bytes = %d ms, expected at least 1500 ms; 2000 ms of sound took %.0f ms\n",
	  ms < 1500 ? "BUG" : "ok", wav ? "WAV header" : "ioctl()", info.fragstotal, info.fragsize, ms, t);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  memcpy (file, header, 44);
  try (0);
  try (1);
  return 0;
}
