/* A process that sends to its own queue gets the signal of mq_notify() before
   the message is in the queue. */
#include "common.h"
static mqd_t m;
static volatile int got, received, err;
static void handler (int s)
{
  char b[64];
  got++;
  received = mq_receive (m, b, sizeof b, NULL);
  err = errno;
}
static int child (int flags)
{
  struct sigevent ev = { .sigev_notify = SIGEV_SIGNAL, .sigev_signo = SIGUSR1 };
  signal (SIGUSR1, handler);
  m = mq_open ("/selfsend", O_RDWR | flags);
  mq_notify (m, &ev);
  int n = mq_send (m, "hello", 5, 0);
  printf ("   mq_send() = %d, %d signal(s), mq_receive() in the handler = %d, %s\n",
	  n, got, received, received < 0 ? strerror (err) : "ok");
  return received != 5;
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int i = 0; i < 2; i++)
    {
      make ("/selfsend", 4, 64, 0);
      pid_t pid = fork ();
      if (!pid)
	_exit (child (i ? 0 : O_NONBLOCK));
      if (i)
	{
	  /* While that one waits, can others use the queue? */
	  sleep (1);
	  pid_t other = fork ();
	  if (!other)
	    {
	      struct mq_attr a;
	      _exit (mq_getattr (mq_open ("/selfsend", O_RDWR), &a) != 0);
	    }
	  int st = reap (other, 2);
	  printf ("%s: meanwhile, mq_getattr() in another process %s\n", st ? "BUG" : "ok", st == -1 ? "hangs" : st ? "fails" : "works");
	}
      int st = reap (pid, 5);
      printf ("%s: %s queue: mq_receive() in the handler of the notification %s, expected 5\n",
	      st ? "BUG" : "ok", i ? "blocking" : "nonblocking",
	      st == -1 ? "hangs" : st ? "fails" : "returns 5");
      mq_unlink ("/selfsend");
    }
  _exit (0);
}
