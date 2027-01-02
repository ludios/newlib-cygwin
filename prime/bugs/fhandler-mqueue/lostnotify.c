/* If mq_send() had to wait, it sends no signal although the queue has become
   empty before its message arrives. */
#include "common.h"
static volatile int got;
static void handler (int s) { got++; }
static void test (int max)
{
  char b[64];
  struct sigevent ev = { .sigev_notify = SIGEV_SIGNAL, .sigev_signo = SIGUSR1 };
  int lost = 0, rounds = 50;
  for (int i = 0; i < rounds; i++)
    {
      mqd_t m = make ("/lostnotify", max, 64, 0);
      for (int j = 0; j < max; j++)
	mq_send (m, "1", 1, 0);
      pid_t pid = fork ();
      if (!pid)
	_exit (mq_send (m, "2", 1, 0) != 0);	/* waits, the queue is full */
      usleep (50000);
      struct mq_attr a = { O_NONBLOCK }, now;
      mq_setattr (m, &a, NULL);
      /* As the manual page says: register first, then empty the queue. */
      got = 0;
      mq_notify (m, &ev);
      int count = 0;
      while (mq_receive (m, b, sizeof b, NULL) >= 0)
	count++;
      /* Either it got all messages, or the last one gives a signal. */
      int st = reap (pid, 5);
      usleep (20000);
      mq_getattr (m, &now);
      if (count < max + 1 && !got && !lost++)
	printf ("   received %d, then the queue was empty.  Now it has %ld, signals: %d, sender's status: %d\n",
		count, now.mq_curmsgs, got, st);
      mq_close (m);
      mq_unlink ("/lostnotify");
    }
  printf ("%s: mq_maxmsg %d: %d of %d messages came into the empty queue without a signal, expected 0\n",
	  lost ? "BUG" : "ok", max, lost, rounds);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  signal (SIGUSR1, handler);
  test (1);
  test (10);
}
