/* close(), exec() and the end of a process don't undo mq_notify(), only mq_close() does. */
#include "common.h"
static void handler (int s) { }
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct sigevent ev = { .sigev_notify = SIGEV_SIGNAL, .sigev_signo = SIGUSR1 };
  signal (SIGUSR1, handler);
  mqd_t m = make ("/noclose", 4, 64, 0), m2 = mq_open ("/noclose", O_RDWR);
  mq_notify (m, &ev);
  close (m);
  errno = 0;
  int n = mq_notify (m2, &ev);
  printf ("%s: mq_notify() after close(): %d, %s, expected success\n", n ? "BUG" : "ok", n, strerror (errno));
  mq_notify (m2, NULL);

  /* A child that has ended, but not been waited for. */
  pid_t pid = fork ();
  if (!pid)
    {
      mq_notify (m2, &ev);
      _exit (0);
    }
  sleep (1);
  errno = 0;
  n = mq_notify (m2, &ev);
  printf ("%s: mq_notify() after the end of the registered process: %d, %s, expected success\n", n ? "BUG" : "ok", n, strerror (errno));
  mq_notify (m2, NULL);
  waitpid (pid, NULL, 0);

  /* A child that runs another program, which knows nothing of the queue. */
  pid = fork ();
  if (!pid)
    {
      mq_notify (m2, &ev);
      execlp ("sleep", "sleep", "2", NULL);
    }
  sleep (1);
  mq_send (m2, "x", 1, 0);
  waitpid (pid, &n, 0);
  printf ("%s: after exec(), a message arrived: sleep ended with status %d, expected 0 (signal %d is SIGUSR1)\n", n ? "BUG" : "ok", n, SIGUSR1);
  mq_unlink ("/noclose");
}
