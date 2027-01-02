/* If cygserver refuses a request or ends, the functions must return -1. */
#include "server.h"
struct m { long type; char text[100]; };
int
main (void)
{
  /* 1. Too many processes use cygserver (by default, more than 62). */
  server_config = "kern.srv.process_cache_size 3\n";
  start_server ();
  struct m m = { 1 };
  struct msqid_ds ds;
  int id = msgget (IPC_PRIVATE, 0600), p[2];
  pid_t pid[2];
  char c;
  pipe (p);
  for (int i = 0; i < 2; i++)
    if (!(pid[i] = fork ()))
      {
	msgctl (id, IPC_STAT, &ds);
	write (p[1], "x", 1);
	pause ();
      }
  read (p[0], &c, 1), read (p[0], &c, 1);
  pid_t last = fork ();
  if (!last)
    {
      errno = 0;
      ssize_t n = msgrcv (id, &m, 100, 0, IPC_NOWAIT);
      printf ("%s: msgrcv() of an empty queue, with a full process cache: returned %zd, errno %d, expected -1, %d\n",
	      n == -1 ? "ok" : "BUG", n, errno, EAGAIN);
      _exit (0);
    }
  waitpid (last, NULL, 0);
  for (int i = 0; i < 2; i++)
    kill (pid[i], SIGKILL), waitpid (pid[i], NULL, 0);
  sleep (1);
  /* 2. cygserver ends while msgrcv() waits. */
  if (!(pid[0] = fork ()))
    {
      errno = 0;
      ssize_t n = msgrcv (id, &m, 100, 0, 0);
      printf ("%s: msgrcv() of an empty queue, cygserver was killed: returned %zd, errno %d, expected -1\n",
	      n == -1 ? "ok" : "BUG", n, errno);
      _exit (0);
    }
  sleep (1);
  stop_server ();
  waitpid (pid[0], NULL, 0);
}
