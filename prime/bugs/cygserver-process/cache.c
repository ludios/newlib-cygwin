/* cygserver -p 124 must notice that processes ended, so that others can use it.
   With more than 62 processes, it waits with several threads.  */
#include "server.h"

static int
by_number (const void *a, const void *b)
{
  return ((const int *) a)[1] - ((const int *) b)[1];
}

/* Fill the cache with MAX processes, kill the 20 that are first in cygserver's
   list, which is sorted by the Windows pid, and try again. */
static void
test (const char *max)
{
  int count = atoi (max), child[count][2], p[2], result, failed = 0;
  start_server ("-p", max);
  pipe (p);
  for (int i = 0; i < count; i++)
    {
      if (!(child[i][0] = fork ()))
	{
	  result = msgget (4711, IPC_CREAT | 0600) == -1 && errno == EAGAIN;
	  write (p[1], &result, sizeof result);
	  for (;;)
	    pause ();
	}
      child[i][1] = cygwin_internal (CW_CYGWIN_PID_TO_WINPID, child[i][0]);
      read (p[0], &result, sizeof result);
      failed += result;
    }
  printf ("   -p %s: %d processes, refused: %d\n", max, count, failed);
  qsort (child, count, sizeof child[0], by_number);
  for (int i = 0; i < 20; i++)
    {
      kill (child[i][0], SIGKILL);
      waitpid (child[i][0], NULL, 0);
    }
  sleep (5);
  pid_t last = fork ();
  if (!last)
    {
      errno = 0;
      int id = msgget (4711, IPC_CREAT | 0600);
      int e = errno;
      printf ("%s: cygserver -p %s: 5 s after 20 of %d processes have ended, msgget() in a new one: "
	      "%s, errno %d (%s), expected: success\n",
	      id == -1 ? "BUG" : "ok", max, count, id == -1 ? "failed" : "succeeded", e, strerror (e));
      _exit (0);
    }
  waitpid (last, NULL, 0);
  for (int i = 20; i < count; i++)
    kill (child[i][0], SIGKILL);
  for (int i = 20; i < count; i++)
    waitpid (child[i][0], NULL, 0);
  stop_server ();
}

int
main (int argc, char **argv)
{
  test ("30");			/* Default is 62, and that works. */
  test (argc > 1 ? argv[1] : "80");
}
