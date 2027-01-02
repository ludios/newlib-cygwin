/* fragment.c: SNDCTL_DSP_SETFRAGMENT with large fragments makes write() write
   behind a buffer of 0 bytes, into other blocks of malloc(). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <sys/soundcard.h>

static char sound[20000];
static char *block[1000];

static void
try (unsigned fragment)
{
  fflush (stdout);
  pid_t pid = fork ();
  if (pid == 0)
    {
      int fd = open ("/dev/dsp", O_WRONLY), changed = 0;
      audio_buf_info info = { 0 };
      int res = ioctl (fd, SNDCTL_DSP_SETFRAGMENT, &fragment);
      int err = errno;
      memset (sound, 0x80, sizeof sound);
      for (int i = 0; i < 1000; i++)
	memset (block[i] = malloc (24), 0xaa, 24);
      free (block[500]);
      errno = 0;
      ssize_t size = write (fd, sound, sizeof sound);
      int err2 = errno;
      for (int i = 0; i < 1000; i++)
	if (i != 500)
	  for (int j = 0; j < 24; j++)
	    changed += block[i][j] != (char) 0xaa;
      ioctl (fd, SNDCTL_DSP_GETOSPACE, &info);
      printf ("%s: SETFRAGMENT 0x%08x returned %d, write() returned %zd (errno %d) and changed"
	      " %d bytes of other malloc() blocks, expected 0; fragments: %d * %d\n",
	      changed ? "BUG" : "ok", fragment, res, size, size < 0 ? err2 : 0, changed, info.fragstotal, info.fragsize);
      _exit (0);
    }
  int status;
  waitpid (pid, &status, 0);
  if (status)
    printf ("BUG: SETFRAGMENT 0x%08x: child ended with status 0x%x\n", fragment, status);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  try (0x0002000d);
  try (0x7fff000d);
  try (0xffff000d);
  try (0x7fff0017);
  try (0x7fff0018);
  try (0x0004001e);
  try (0x0002001f);
  try (0x00020020);
  return 0;
}
