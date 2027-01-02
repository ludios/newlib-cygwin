/* A struct aiocb on the stack whose members are all set one by one, without
   clearing the others, which only the C library knows.  */
#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static char buf[100];
  int fd = open ("garbage.tmp", O_RDWR | O_CREAT | O_TRUNC, 0600);
  unlink ("garbage.tmp");
  pid_t pid = fork ();
  if (!pid)
    {
      struct aiocb cb;
      memset (&cb, 0x55, sizeof cb); /* as if uninitialized */
      cb.aio_fildes = fd;
      cb.aio_buf = buf;
      cb.aio_nbytes = 100;
      cb.aio_offset = 0;
      cb.aio_reqprio = 0;
      cb.aio_sigevent.sigev_notify = SIGEV_NONE;
      for (int i = 0; i < 2; i++)
	{
	  if (aio_write (&cb)) { perror ("aio_write"); _exit (1); }
	  while (aio_error (&cb) == EINPROGRESS) usleep (1000);
	  if (aio_return (&cb) != 100) _exit (2);
	  usleep (100000);
	}
      _exit (0);
    }
  int st;
  for (int i = 0; waitpid (pid, &st, WNOHANG) == 0; i++)
    {
      if (i == 50) { printf ("BUG: child hangs, expected exit status 0\n"); kill (pid, SIGKILL); return 0; }
      usleep (100000);
    }
  printf ("%s: child: status %#x, expected 0\n", st ? "BUG" : "ok", st);
}
