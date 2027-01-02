/* huge.c: write() of 2 GB or more fails with EFAULT, and one of 4 GB or more
   tells that it has written everything, but hasn't. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <sys/ioctl.h>
#include <sys/soundcard.h>

static void
try (size_t size)
{
  pid_t pid = fork ();
  if (pid == 0)
    {
      /* A sparse file costs no memory. */
      char name[] = "hugeXXXXXX";
      int file = mkstemp (name);
      unlink (name);
      ftruncate (file, size);
      char *data = mmap (NULL, size, PROT_READ, MAP_SHARED, file, 0);
      if (data == MAP_FAILED)
	{
	  perror ("mmap");
	  _exit (1);
	}
      int fd = open ("/dev/dsp", O_WRONLY | O_NONBLOCK);
      audio_buf_info info;
      write (fd, data, 1);	/* allocates the buffers */
      errno = 0;
      ssize_t res = write (fd, data, size);
      int err = res < 0 ? errno : 0;
      ioctl (fd, SNDCTL_DSP_GETOSPACE, &info);
      int room = info.fragstotal * info.fragsize;
      printf ("%s: nonblocking write() of %zu bytes returned %zd (errno %d), expected about %d, which is what fits\n",
	      res <= 0 || res > room ? "BUG" : "ok", size, res, err, room);
      raise (SIGKILL);
    }
  waitpid (pid, NULL, 0);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  try (0x7fffffff);
  try (3UL << 30);
  try (4UL << 30);
  return 0;
}
