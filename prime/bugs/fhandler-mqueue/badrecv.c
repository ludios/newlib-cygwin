/* mq_receive() with a bad pointer damages the queue, so that the next process that uses it dies. */
#include "common.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char b[64];
  mqd_t m = make ("/badrecv", 4, 64, O_NONBLOCK);
  mq_send (m, "first", 5, 0);
  if (!fork ())
    {
      int n = mq_receive (m, (void *) 16, 64, NULL);
      printf ("   bad pointer: mq_receive() = %d, %s\n", n, strerror (errno));
      _exit (0);
    }
  wait (NULL);
  pid_t pid = fork ();
  if (!pid)
    {
      int n = mq_receive (m, b, sizeof b, NULL);
      printf ("   other process: mq_receive() = %d, %s\n", n, strerror (errno));
      _exit (0);
    }
  int st = reap (pid, 5);
  printf ("%s: status of another process that calls mq_receive(): %#x, expected 0\n", st ? "BUG" : "ok", st);
  mq_unlink ("/badrecv");
}
