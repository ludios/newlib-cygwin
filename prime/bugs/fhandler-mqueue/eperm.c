/* If a signal comes while mq_send() waits for the queue's mutex, which other
   processes use, it fails with EPERM. */
#include "common.h"
static void handler (int s) { }
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  enum { SIZE = 1048576 };
  char *b = calloc (1, SIZE);
  mqd_t m = make ("/eperm", 4, SIZE, O_NONBLOCK);
  pid_t pid[3];
  for (int i = 0; i < 3; i++)
    if (!(pid[i] = fork ()))
      for (time_t end = time (NULL) + 15; time (NULL) < end;)
	{
	  mq_send (m, b, SIZE, 0);
	  mq_receive (m, b, SIZE, NULL);
	}
  struct sigaction sa = { .sa_handler = handler, .sa_flags = SA_RESTART };
  sigaction (SIGALRM, &sa, NULL);
  struct itimerval it = { { 0, 2000 }, { 0, 2000 } };
  setitimer (ITIMER_REAL, &it, NULL);
  int count[200] = { 0 }, calls = 0;
  for (time_t end = time (NULL) + 8; time (NULL) < end; calls++)
    {
      errno = 0;
      if (mq_send (m, b, SIZE, 0))
	count[errno]++;
      errno = 0;
      if (mq_receive (m, b, SIZE, NULL) < 0)
	count[errno]++;
    }
  for (int i = 0; i < 200; i++)
    if (count[i])
      printf ("   %d x %s\n", count[i], strerror (i));
  printf ("%s: %d rounds of mq_send() and mq_receive(), %d failed with EPERM, expected 0\n",
	  count[EPERM] ? "BUG" : "ok", calls, count[EPERM]);
  for (int i = 0; i < 3; i++)
    kill (pid[i], SIGKILL);
  mq_unlink ("/eperm");
}
