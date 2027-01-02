#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <mqueue.h>
#include <signal.h>
#include <time.h>
#include <poll.h>
#include <limits.h>
#include <pthread.h>
#include <sys/time.h>
#include <sys/stat.h>
#include <sys/wait.h>
static mqd_t make (const char *name, long maxmsg, long msgsize, int flags)
{
  struct mq_attr a = { 0, maxmsg, msgsize, 0 };
  mq_unlink (name);
  mqd_t m = mq_open (name, O_CREAT | O_EXCL | O_RDWR | flags, 0600, &a);
  if (m == (mqd_t) -1)
    {
      perror ("mq_open");
      exit (2);
    }
  return m;
}
/* Wait for pid, at most SEC seconds.  Return its status, or -1 after killing it. */
static int reap (pid_t pid, int sec)
{
  int st;
  for (int i = 0; i < sec * 100; i++)
    {
      if (waitpid (pid, &st, WNOHANG) == pid)
	return st;
      usleep (10000);
    }
  kill (pid, SIGKILL);
  for (int i = 0; i < 300 && waitpid (pid, &st, WNOHANG) != pid; i++)
    usleep (10000);
  return -1;
}
