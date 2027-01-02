/* twice.c: two open() of /dev/dsp in a process share the format and the flags,
   as if the second was a dup() of the first.  Needs CC_ARGS=-lwinmm */
#include "hook.h"

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  hook_all ();
  int in = open ("/dev/dsp", O_RDONLY | O_NONBLOCK);
  int out = open ("/dev/dsp", O_WRONLY);
  int f = fcntl (out, F_GETFL);
  printf ("%s: F_GETFL of an O_WRONLY descriptor is 0x%x, expected 0x%x\n",
	  (f & (O_ACCMODE | O_NONBLOCK)) != O_WRONLY ? "BUG" : "ok", f, O_WRONLY);
  FILE *file = fdopen (out, "w");
  printf ("%s: fdopen (fd, \"w\") = %p (%s)\n", file ? "ok" : "BUG", file, file ? "" : strerror (errno));

  /* A program that plays in 44100 Hz and records in 8000 Hz */
  static char sound[200000];
  int rate = 44100, format = AFMT_S16_LE;
  ioctl (out, SNDCTL_DSP_SETFMT, &format);
  ioctl (out, SNDCTL_DSP_SPEED, &rate);
  rate = 8000, format = AFMT_U8;
  ioctl (in, SNDCTL_DSP_SETFMT, &format);
  ioctl (in, SNDCTL_DSP_SPEED, &rate);
  errno = 0;
  int res = write (out, sound, sizeof sound);
  int err = res < 0 ? errno : 0;
  printf ("%s: the output was set to 44100 Hz, 16 bits, but plays in %d Hz, %d bits\n",
	  opened.nSamplesPerSec != 44100 || opened.wBitsPerSample != 16 ? "BUG" : "ok",
	  opened.nSamplesPerSec, opened.wBitsPerSample);
  printf ("%s: blocking write() of %zu bytes returned %d (errno %d)\n",
	  res != sizeof sound ? "BUG" : "ok", sizeof sound, res, err);
  ioctl (out, SNDCTL_DSP_RESET);

  nsent = 0;
  write (out, sound, 500);
  close (out);
  printf ("%s: after write() of 500 bytes and close(), %zu bytes were played\n",
	  nsent != 500 ? "BUG" : "ok", nsent);
  return 0;
}
