/* A bad pointer leaves the queue's mutex locked, and mq_receive() damages the queue. */
#include "common.h"
static mqd_t m;
#define BAD ((void *) 16)
static char b[64];
static int call (int i)
{
  errno = 0;
  switch (i)
    {
    case 0: return mq_getattr (m, BAD);
    case 1: return mq_setattr (m, BAD, NULL);
    case 2: return mq_notify (m, BAD);
    case 3: return mq_send (m, BAD, 5, 0);
    case 4: return mq_receive (m, BAD, 64, NULL);
    case 5: return mq_receive (m, b, 64, BAD);
    }
}
int main (void)
{
  static const char *names[] = { "mq_getattr", "mq_setattr", "mq_notify", "mq_send", "mq_receive", "mq_receive (priority)" };
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int i = 0; i < 6; i++)
    {
      m = make ("/badptr", 4, 64, O_NONBLOCK);
      mq_send (m, "first", 5, 0);
      int p[2];
      pipe (p);
      /* One process passes a bad pointer, and then does something else. */
      pid_t bad = fork ();
      if (!bad)
	{
	  int n = call (i);
	  printf ("   %s: %d, %s\n", names[i], n, strerror (errno));
	  write (p[1], "", 1);
	  sleep (20);
	  _exit (0);
	}
      read (p[0], b, 1);
      /* Another one just uses the queue. */
      pid_t pid = fork ();
      if (!pid)
	{
	  int n;
	  n = mq_send (m, "second", 6, 0);
	  printf ("   other process: mq_send() = %d, ", n);
	  while ((n = mq_receive (m, b, sizeof b, NULL)) >= 0)
	    printf ("mq_receive() = %d, ", n);
	  printf ("%s\n", strerror (errno));
	  _exit (0);
	}
      int st = reap (pid, 3);
      if (st == 0)
	printf ("ok: %s\n", names[i]);
      else
	printf ("BUG: after %s() with a bad pointer, another process that uses the queue %s, expected success\n",
		names[i], st == -1 ? "hangs" : "dies");
      kill (bad, SIGKILL);
      waitpid (bad, NULL, 0);
      mq_close (m);
      mq_unlink ("/badptr");
    }
}
