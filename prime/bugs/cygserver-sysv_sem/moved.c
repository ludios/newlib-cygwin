/* Two processes wait for semaphores of sets B and C.  Meanwhile set A, which is
   older, gets removed.  Then B and C get incremented. */
#include "server.h"

static pid_t
waiter (int id)
{
  pid_t pid = fork ();
  if (!pid)
    _exit (op (id, 0, -1, 0) ? errno : 0);
  while (get (id, 0, GETNCNT) != 1)
    usleep (10000);
  return pid;
}

static int
ended (pid_t pid)
{
  for (int i = 0; i < 50; i++, usleep (100000))
    if (waitpid (pid, NULL, WNOHANG) == pid)
      return 1;
  return 0;
}

int
main (void)
{
  start_server ();
  int a = semget (IPC_PRIVATE, 1, 0600);
  int b = semget (IPC_PRIVATE, 1, 0600);
  int c = semget (IPC_PRIVATE, 1, 0600);
  semctl (a, 0, SETVAL, (union semun) { .val = 0 });
  semctl (b, 0, SETVAL, (union semun) { .val = 0 });
  semctl (c, 0, SETVAL, (union semun) { .val = 0 });
  pid_t pb = waiter (b), pc = waiter (c);
  if (semctl (a, 0, IPC_RMID)) perror ("IPC_RMID");
  op (b, 0, 1, 0);
  int eb = ended (pb);
  int nb = get (b, 0, GETNCNT), nc = get (c, 0, GETNCNT);
  printf ("%s: nobody waits for B, one process for C: GETNCNT is %d and %d, expected 0 and 1\n",
	  nb == 0 && nc == 1 ? "ok" : "BUG", nb, nc);
  op (c, 0, 1, 0);
  int ec = ended (pc);
  printf ("%s: after semop (+1), the process that waits for C %s (value of C: %d), expected: goes on\n",
	  ec ? "ok" : "BUG", ec ? "goes on" : "still sleeps after 5 s", get (c, 0, GETVAL));
  kill (pb, SIGKILL);
  kill (pc, SIGKILL);
  semctl (b, 0, IPC_RMID);
  semctl (c, 0, IPC_RMID);
  stop_server ();
}
