/* A child uses a semaphore that its parent has made, with SEM_UNDO, and ends. */
#include "server.h"

int
main (void)
{
  start_server ();
  int id = semget (IPC_PRIVATE, 1, 0600);
  if (id < 0) { perror ("semget"); return 2; }
  semctl (id, 0, SETVAL, (union semun) { .val = 1 });
  pid_t pid = fork ();
  if (!pid)
    {
      int r = op (id, 0, -1, SEM_UNDO);
      _exit (r ? errno : 0);
    }
  int status;
  waitpid (pid, &status, 0);
  sleep (2);
  int val = get (id, 0, GETVAL);
  printf ("%s: a child took the semaphore with SEM_UNDO (status %#x) and exited: value is %d, expected 1\n",
	  val == 1 ? "ok" : "BUG", status, val);

  /* 30 undo structures are never freed */
  int i, err = 0;
  for (i = 0; i < 40 && !err; i++)
    {
      pid = fork ();
      if (!pid)
	_exit (op (id, 0, 1, SEM_UNDO) ? errno : 0);
      waitpid (pid, &status, 0);
      err = WEXITSTATUS (status);
    }
  printf ("%s: semop() with SEM_UNDO in new child %d: %s, expected success\n",
	  err ? "BUG" : "ok", i, strerror (err));
  semctl (id, 0, IPC_RMID);
  stop_server ();
}
