/* forkread.c: after read(), write() and fork(), read() in the child records
   beyond the end of its buffer, into other blocks of malloc(). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <sys/soundcard.h>

static unsigned char sound[20000];
static unsigned char *block[1000];

int
main (void)
{
  /* 2 fragments of 32 bytes */
  int fragment = 2 << 16 | 5, status;
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int i = 0; i < 1000; i++)
    block[i] = malloc (64);
  /* Leave holes, one of which becomes the buffer. */
  for (int i = 0; i < 1000; i += 20)
    free (block[i]);
  int fd = open ("/dev/dsp", O_RDWR);
  ioctl (fd, SNDCTL_DSP_SETFRAGMENT, &fragment);
  read (fd, sound, 1);			/* allocates 2 * 32 bytes */
  memset (sound, 0x80, sizeof sound);
  write (fd, sound, 1);			/* makes fragments larger */
  pid_t pid = fork ();
  if (pid == 0)
    {
      audio_buf_info info;
      int changed = 0;
      for (int i = 0; i < 1000; i++)
	if (i % 20)
	  memset (block[i], 0xaa, 64);
      int res = read (fd, sound, 2000);
      for (int i = 0; i < 1000; i++)
	if (i % 20)
	  for (int j = 0; j < 64; j++)
	    changed += block[i][j] != 0xaa;
      ioctl (fd, SNDCTL_DSP_GETISPACE, &info);
      printf ("%s: read() in the child returned %d and changed %d bytes of other"
	      " malloc() blocks, expected 0; fragments: %d * %d\n",
	      changed ? "BUG" : "ok", res, changed, info.fragstotal,
	      info.fragsize);
      _exit (0);
    }
  waitpid (pid, &status, 0);
  if (status)
    printf ("BUG: child ended with status 0x%x\n", status);
  return 0;
}
