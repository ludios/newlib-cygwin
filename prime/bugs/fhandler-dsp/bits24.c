/* explore: what is heard of a 24-bit WAV */
#include "hook.h"
#include "loop.h"
#include <pthread.h>
#include <math.h>

static _Alignas (16) unsigned char buf[200000];

static void
play (int bits, float level)
{
  int n = 48000 / 2 * 2 * bits / 8;
  struct { char r[4]; int l; char w[8]; int fl; short tag, ch; int rate, avg; short align, bits; char d[4]; int dl; } h
    = { "RIFF", 36 + n, "WAVEfmt ", 16, 1, 2, 48000, 48000 * bits / 4, bits / 4, bits, "data", n };
  memcpy (buf, &h, 44);
  for (int i = 0; i < n; i += bits / 8)
    {
      int v = level * 0x7fffff00;
      memcpy (buf + 44 + i, (char *) &v + 4 - bits / 8, bits / 8);
    }
  pthread_t t;
  loop_stop = loop_ready = nheard = 0;
  pthread_create (&t, 0, loop_thread, 0);
  while (!loop_ready) usleep (1000);
  if (loop_ready < 0) return;
  int fd = open ("/dev/dsp", O_WRONLY);
  write (fd, buf, 44 + n); usleep (200000); ioctl (fd, SNDCTL_DSP_RESET);
  close (fd);
  usleep (200000);
  loop_stop = 1;
  pthread_join (t, 0);
  printf ("%d bits: played %.3f, recorded %d samples (%d Hz, %d ch, %d bits)\n", bits, level, nheard, loop_rate, loop_channels, loop_bits);
  /* histogram */
  int hist[41] = { 0 };
  for (int i = 0; i < nheard; i++)
    { int b = (int) roundf ((heard[i] + 1) * 20); if (b >= 0 && b <= 40) hist[b]++; }
  for (int i = 0; i < 41; i++) if (hist[i] > 50) printf ("  %.2f: %d\n", i / 20. - 1, hist[i]);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  hook_all ();
  play (16, 0.25);
  printf ("  blocks %d failed %d\n", nblocks, nfailed);
  play (24, 0.25);
  printf ("  blocks %d failed %d\n", nblocks, nfailed);
  play (32, 0.25);
  play (24, 0.25);
  return 0;
}
