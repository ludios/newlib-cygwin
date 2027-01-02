/* timer_create() with invalid arguments must fail with EINVAL.  */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static void
try (const char *what, clockid_t clock, int notify, int signo)
{
  timer_t t;
  struct sigevent ev = {.sigev_notify = notify, .sigev_signo = signo};
  errno = 0;
  int res = timer_create (clock, &ev, &t);
  printf ("%s: timer_create() with %s = %d, %s, expected -1, %s\n",
	  res == -1 && errno == EINVAL ? "ok" : "BUG", what, res,
	  strerror (errno), strerror (EINVAL));
  if (res)
    return;
  pid_t pid = fork ();
  if (!pid)
    {
      struct itimerspec it = {{0, 10000000}, {0, 10000000}};
      timer_create (clock, &ev, &t);
      errno = 0;
      res = timer_settime (t, 0, &it, NULL);
      printf ("  timer_settime() = %d, %s\n", res, strerror (errno));
      usleep (500000);
      puts ("  deleting");
      timer_delete (t);
      puts ("  done");
      _exit (0);
    }
  int status = -1, r = 0;
  for (int i = 0; i < 30 && !(r = waitpid (pid, &status, WNOHANG)); i++)
    usleep (100000);
  if (r == pid)
    printf ("  then the child ended with status 0x%x\n", status);
  else
    puts ("  then the child hangs");
  kill (pid, SIGKILL);
  kill (pid, SIGKILL);
}

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  try ("clock 15", 15, SIGEV_SIGNAL, SIGUSR1);
  try ("signal 0", CLOCK_MONOTONIC, SIGEV_SIGNAL, 0);
  try ("signal -5", CLOCK_MONOTONIC, SIGEV_SIGNAL, -5);
  try ("signal 1000", CLOCK_MONOTONIC, SIGEV_SIGNAL, 1000);
  try ("signal 100000000", CLOCK_MONOTONIC, SIGEV_SIGNAL, 100000000);
  try ("sigev_notify 99", CLOCK_MONOTONIC, 99, SIGUSR1);
  _exit (0);
}
