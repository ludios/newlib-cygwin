/* wavodd.c: a WAV file with a chunk of odd length isn't understood, because the
   padding byte after it isn't skipped.  Needs CC_ARGS=-lwinmm */
#include "hook.h"

static _Alignas (16) unsigned char file[2000];

static void
try (int len)
{
  int pad = len & 1, n = 0;
  unsigned char *p = file;
  memset (file, 0, sizeof file);
  p = mempcpy (p, "RIFF\xc8\7\0\0WAVEJUNK", 16);
  *p = len;
  p += 4 + len + pad;
  p = mempcpy (p, "fmt \x10\0\0\0\1\0\2\0\x44\xac\0\0\x10\xb1\2\0\4\0\x10\0data\xff\3\0\0", 32);
  nsent = 0;
  int fd = open ("/dev/dsp", O_WRONLY);
  write (fd, file, p - file + 1000);
  close (fd);
  printf ("%s: first chunk has %d bytes%s: plays %zu bytes in %d Hz, %d bits; expected 1000 bytes in 44100 Hz, 16 bits\n",
	  opened.nSamplesPerSec == 44100 && nsent == 1000 ? "ok" : "BUG", len, pad ? " and a padding byte" : "", nsent, opened.nSamplesPerSec, opened.wBitsPerSample);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  hook_all ();
  try (28);
  try (27);
  return 0;
}
