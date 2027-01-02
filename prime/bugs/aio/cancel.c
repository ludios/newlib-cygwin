/* aio_cancel() as the first aio function of a process.  */
#include <aio.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <signal.h>

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("cancel.tmp", O_RDWR | O_CREAT | O_TRUNC, 0600);
  unlink ("cancel.tmp");
  pid_t pid = fork ();
  if (!pid)
    {
      alarm (5);
      _exit (aio_cancel (fd, NULL) == AIO_ALLDONE ? 0 : 1);
    }
  int st;
  waitpid (pid, &st, 0);
  if (WIFSIGNALED (st))
    printf ("BUG: aio_cancel() as the first aio function: %s, expected AIO_ALLDONE\n",
	    strsignal (WTERMSIG (st)));
  else
    printf ("%s: aio_cancel() returned, status %x\n", st ? "BUG" : "ok", st);
}
