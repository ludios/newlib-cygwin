/* A process takes a semaphore with SEM_UNDO, then calls exec().  POSIX: the new
   program inherits the semadj values, so it still has the semaphore. */
#include "server.h"

int
main (int argc, char **argv)
{
  if (argc > 1)
    {
      sleep (4);
      return 0;
    }
  start_server ();
  key_t key = 0x1234568;
  int id = semget (key, 1, IPC_CREAT | 0600);
  semctl (id, 0, SETVAL, (union semun) { .val = 1 });
  pid_t pid = fork ();
  if (!pid)
    {
      semget (key, 1, 0600);	/* Makes cygserver look for the end of this process */
      if (op (id, 0, -1, SEM_UNDO))
	perror ("semop");
      execl (argv[0], argv[0], "x", (char *) 0);
      _exit (1);
    }
  sleep (2);
  int alive = !kill (pid, 0), val = get (id, 0, GETVAL);
  printf ("%s: the process that has the semaphore %s: value is %d, expected 0\n",
	  alive && val ? "BUG" : "ok", alive ? "still runs after exec()" : "is gone", val);
  waitpid (pid, NULL, 0);
  sleep (1);
  val = get (id, 0, GETVAL);
  printf ("%s: the process has ended: value is %d, expected 1\n", val == 1 ? "ok" : "BUG", val);
  semctl (id, 0, IPC_RMID);
  stop_server ();
}
