/* Processes exit, which makes cygserver undo their semop() calls, while others
   call semop() with SEM_UNDO on the same set. */
#include "server.h"
#include <time.h>

int
main (int argc, char **argv)
{
  int seconds = argc > 1 ? atoi (argv[1]) : 20, p[2];
  start_server ();
  key_t key = 0x1234567;
  int id = semget (key, 2, IPC_CREAT | 0600);
  if (id < 0) { perror ("semget"); return 2; }
  semctl (id, 0, SETVAL, (union semun) { .val = 100 });
  semctl (id, 1, SETVAL, (union semun) { .val = 100 });
  pipe (p);
  fcntl (p[0], F_SETFL, O_NONBLOCK);
  signal (SIGCHLD, SIG_IGN);
  pid_t busy[3];
  for (int i = 0; i < 3; i++)
    if (!(busy[i] = fork ()))
      {
	for (;;)
	  if (op (id, 1, 1, SEM_UNDO) || op (id, 1, -1, SEM_UNDO))
	    { perror ("semop"); _exit (1); }
	  else
	    write (p[1], "s", 1);
      }
  /* Processes that exit without giving the semaphore back */
  time_t end = time (NULL) + seconds, last = time (NULL);
  int exits = 0, ops = 0, hung = 0;
  while (time (NULL) < end && !hung)
    {
      if (time (NULL) - last < 1)
	{
	  if (!fork ())
	    {
	      /* semget() makes cygserver wait for the end of this process */
	      semget (key, 2, 0600);
	      op (id, 0, -1, SEM_UNDO);
	      _exit (0);
	    }
	  exits++;
	}
      usleep (20000);
      char buf[4096];
      ssize_t r = read (p[0], buf, sizeof buf);
      if (r > 0)
	ops += r, last = time (NULL);
      else if (time (NULL) - last >= 5)
	hung = 1;
    }
  printf ("%s: after %d exits and %d pairs of semop(), all semop() calls %s\n",
	  hung ? "BUG" : "ok", exits, ops, hung ? "have been hanging for 5 s" : "still work");
  for (int i = 0; i < 3; i++)
    kill (busy[i], SIGKILL);
  kill (server, SIGKILL);
}
