/* mq_open() allows queues with more than 2 GB, but the links between the
   messages only have 31 bits. */
#include "common.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  enum { SIZE = 1048576, COUNT = 2100 };
  struct mq_attr a = { 0, COUNT, SIZE, 0 };
  mq_unlink ("/overflow");
  mqd_t m = mq_open ("/overflow", O_CREAT | O_EXCL | O_RDWR | O_NONBLOCK, 0600, &a);
  if (m == (mqd_t) -1)
    {
      printf ("ok: mq_open(): %s\n", strerror (errno));
      return 0;
    }
  pid_t pid = fork ();
  if (!pid)
    {
      int i;
      for (i = 0; i < COUNT; i++)
	if (mq_send (m, "x", 1, 0))
	  break;
      printf ("%s: sent %d messages of 1 byte, then: %s, expected %d\n", i == COUNT ? "ok" : "BUG", i,
	      i == COUNT ? "ok" : strerror (errno), COUNT);
      _exit (0);
    }
  int st = reap (pid, 20);
  if (st)
    printf ("BUG: the process that sends ended with status %#x, expected 0\n", st);
  mq_unlink ("/overflow");
}
