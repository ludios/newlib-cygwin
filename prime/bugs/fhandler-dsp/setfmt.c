/* setfmt.c: SNDCTL_DSP_SETFMT pretends to accept formats that it doesn't
   support.  OSS and Linux set a supported format and return that one. */
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/soundcard.h>

static void
try (const char *name, int format)
{
  int fd = open ("/dev/dsp", O_WRONLY), query = AFMT_QUERY, got = format;
  int res = ioctl (fd, SNDCTL_DSP_SETFMT, &got);
  ioctl (fd, SNDCTL_DSP_SETFMT, &query);
  printf ("%s: SETFMT %s (0x%x) returned %d and told that the format is 0x%x now,"
	  " but it is 0x%x; expected to be told 0x%x\n",
	  res == 0 && got != query ? "BUG" : "ok", name, format, res, got, query, query);
  close (fd);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  try ("AFMT_S16_LE", AFMT_S16_LE);
  try ("AFMT_MU_LAW", AFMT_MU_LAW);
  try ("AFMT_A_LAW", AFMT_A_LAW);
  try ("AFMT_AC3", AFMT_AC3);
  try ("AFMT_S32_LE", 0x1000);
  return 0;
}
