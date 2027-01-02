/* smallfrag.c: with small fragments, read() loses a part of the sound, because
   it doesn't enlarge the buffers as write() does, and as GETBLKSIZE says. */
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <sys/soundcard.h>

static char sound[200000];

static double
now (void)
{
  struct timespec t;
  clock_gettime (CLOCK_MONOTONIC, &t);
  return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

static void
try (int fragment)
{
  /* 176400 bytes per second */
  int fd = open ("/dev/dsp", O_RDONLY), size, rate = 44100, channels = 2, format = AFMT_S16_LE;
  audio_buf_info info;
  ioctl (fd, SNDCTL_DSP_SETFRAGMENT, &fragment);
  ioctl (fd, SNDCTL_DSP_SETFMT, &format);
  ioctl (fd, SNDCTL_DSP_CHANNELS, &channels);
  ioctl (fd, SNDCTL_DSP_SPEED, &rate);
  ioctl (fd, SNDCTL_DSP_GETBLKSIZE, &size);
  read (fd, sound, 4);
  ioctl (fd, SNDCTL_DSP_GETISPACE, &info);
  double t = now ();
  read (fd, sound, 176400);
  t = now () - t;
  printf ("%s: SETFRAGMENT 0x%08x: recording 1000 ms of sound took %.0f ms; GETBLKSIZE told %d bytes, but read() uses %d * %d\n",
	  info.fragsize != size || t > 1300 ? "BUG" : "ok", fragment, t, size, info.fragstotal, info.fragsize);
  close (fd);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  try (4 << 16 | 12);
  try (2 << 16 | 10);
  try (2 << 16 | 9);
  try (2 << 16 | 8);
  /* smaller than one sample */
  if (fork () == 0)
    {
      alarm (10);
      try (2 << 16 | 1);
      _exit (0);
    }
  int status;
  wait (&status);
  if (status)
    printf ("BUG: SETFRAGMENT 0x00020001: read() didn't end within 10 s\n");
  return 0;
}
