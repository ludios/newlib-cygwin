/* outformat.c: SETFMT accepts AFMT_S8, AFMT_U16_* and AFMT_S16_BE, but write()
   plays the bytes without converting them.  Needs CC_ARGS=-lwinmm */
#include "hook.h"

static void
try (const char *name, int format, const unsigned char in[2],
     const unsigned char expected[2])
{
  int fd = open ("/dev/dsp", O_WRONLY), f = format;
  int res = ioctl (fd, SNDCTL_DSP_SETFMT, &f);
  nsent = 0;
  write (fd, in, 2);
  close (fd);
  printf ("%s %s: SETFMT=%d (0x%x), wrote %02x %02x, waveOutWrite() got %02x %02x"
	  " in %d bits, expected %02x %02x\n",
	  nsent == 2 && memcmp (sent, expected, 2) == 0 ? "ok" : "BUG", name,
	  res, f, in[0], in[1], sent[0], sent[1], opened.wBitsPerSample,
	  expected[0], expected[1]);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  hook_all ();
  try ("AFMT_U8    ", AFMT_U8, (unsigned char[]) { 0x80, 0x81 },
       (unsigned char[]) { 0x80, 0x81 });
  try ("AFMT_S16_LE", AFMT_S16_LE, (unsigned char[]) { 0x34, 0x12 },
       (unsigned char[]) { 0x34, 0x12 });
  try ("AFMT_S8    ", AFMT_S8, (unsigned char[]) { 0, 1 },
       (unsigned char[]) { 0x80, 0x81 });
  try ("AFMT_S16_BE", AFMT_S16_BE, (unsigned char[]) { 0x12, 0x34 },
       (unsigned char[]) { 0x34, 0x12 });
  try ("AFMT_U16_LE", AFMT_U16_LE, (unsigned char[]) { 0, 0x80 },
       (unsigned char[]) { 0, 0 });
  return 0;
}
