/* wavsize.c: a WAV file whose header doesn't know its size, as ffmpeg writes it
   into a pipe, is played as noise in the default format.
   Needs CC_ARGS=-lwinmm */
#include "hook.h"

/* What "ffmpeg -i FILE -f wav - > /dev/dsp" writes, for 44100 Hz mono */
static _Alignas (16) unsigned char file[2000] =
  "RIFF\xff\xff\xff\xffWAVEfmt \x10\0\0\0\1\0\1\0\x44\xac\0\0\x88\x58\1\0\2\0\x10\0"
  "LIST\x1a\0\0\0INFOISFT\x0d\0\0\0Lavf63.1.103\0\0data\xff\xff\xff\xff";

static void
try (const char *what, unsigned size)
{
  memcpy (file + 4, &size, 4);
  nsent = 0;
  int fd = open ("/dev/dsp", O_WRONLY);
  int res = write (fd, file, sizeof file);
  close (fd);
  printf ("%s: %s (RIFF size 0x%08x): write() returned %d, plays %zu bytes in %d Hz, %d bits; expected %zu bytes in 44100 Hz, 16 bits\n",
	  opened.nSamplesPerSec == 44100 && opened.wBitsPerSample == 16 && nsent == sizeof file - 78 ? "ok" : "BUG",
	  what, size, res, nsent, opened.nSamplesPerSec, opened.wBitsPerSample, sizeof file - 78);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  hook_all ();
  try ("normal file", sizeof file - 8);
  try ("ffmpeg into a pipe", 0xffffffff);
  try ("more than 2 GB", 0x90000000);
  try ("unknown size", 0);
  return 0;
}
