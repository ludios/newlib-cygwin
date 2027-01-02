/* lio_listio(): the sigevent needn't exist anymore when the list is done.  */
#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

static volatile int value;
static void handler (int sig, siginfo_t *si, void *c) { value = si->si_value.sival_int; }
static char buf[100];
static struct aiocb cb;
static int p[2];

__attribute__ ((noinline)) static void start (void)
{
  struct sigevent sig = { .sigev_notify = SIGEV_SIGNAL, .sigev_signo = SIGUSR1,
			  .sigev_value.sival_int = 42 };
  struct aiocb *l[1] = { &cb };
  if (lio_listio (LIO_NOWAIT, l, 1, &sig)) perror ("lio_listio");
}
__attribute__ ((noinline)) static void clobber (void)
{
  volatile char a[2000];
  for (int i = 0; i < sizeof a; i++) a[i] = 0x55;
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t pid = fork ();
  if (!pid)
    {
      struct sigaction sa = { .sa_sigaction = handler, .sa_flags = SA_SIGINFO };
      sigaction (SIGUSR1, &sa, NULL);
      pipe (p);
      cb = (struct aiocb) { .aio_fildes = p[0], .aio_buf = buf, .aio_nbytes = 5, .aio_lio_opcode = LIO_READ,
			    .aio_sigevent.sigev_notify = SIGEV_NONE };
      start ();
      clobber ();
      write (p[1], "hello", 5);
      for (int i = 0; i < 20 && !value; i++) usleep (100000);
      printf ("%s: buffer \"%s\", signal of the list delivered the value %d, expected 42\n",
	      value == 42 ? "ok" : "BUG", buf, value);
      _exit (0);
    }
  int st;
  waitpid (pid, &st, 0);
  if (WIFSIGNALED (st)) printf ("BUG: child: %s\n", strsignal (WTERMSIG (st)));
}
