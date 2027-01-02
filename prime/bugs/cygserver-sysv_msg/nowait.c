/* Two processes send a small message with IPC_NOWAIT to an empty queue at the
   same time. There is room for both, so neither must fail with EAGAIN. */
#include "server.h"
enum { SIZE = 500, ROUNDS = 300 };
struct m { long type; char text[SIZE]; };
int
main (void)
{
  start_server ();
  int id = msgget (IPC_PRIVATE, 0600), go[2][2], done[2], failed = 0, rounds;
  pid_t pid[2];
  pipe (done);
  for (int i = 0; i < 2; i++)
    {
      pipe (go[i]);
      if (!(pid[i] = fork ()))
	{
	  struct m m = { 1 };
	  char c;
	  while (read (go[i][0], &c, 1) == 1 && c)
	    {
	      int r = msgsnd (id, &m, SIZE, IPC_NOWAIT) ? errno : 0;
	      write (done[1], &r, sizeof r);
	    }
	  _exit (0);
	}
    }
  for (rounds = 0; rounds < ROUNDS; rounds++)
    {
      struct msqid_ds ds;
      int r[2];
      msgctl (id, IPC_STAT, &ds);
      if (ds.msg_qnum || ds.msg_qbytes < 2 * SIZE) { puts ("queue not empty"); break; }
      write (go[0][1], "x", 1);
      write (go[1][1], "x", 1);
      for (int i = 0; i < 2; i++)
	{
	  read (done[0], &r[i], sizeof (int));
	  if (r[i] && r[i] != EAGAIN) printf ("%s\n", strerror (r[i]));
	  failed += r[i] == EAGAIN;
	}
      struct m m;
      for (int i = 0; i < 2; i++)
	if (!r[i])
	  msgrcv (id, &m, SIZE, 0, 0);
    }
  for (int i = 0; i < 2; i++)
    {
      write (go[i][1], "", 1);
      waitpid (pid[i], NULL, 0);
    }
  printf ("%s: two senders, an empty queue with room for both: msgsnd() with IPC_NOWAIT failed with EAGAIN %d times in %d rounds, expected 0\n",
	  failed ? "BUG" : "ok", failed, ROUNDS);
  msgctl (id, IPC_RMID, NULL);
  stop_server ();
}
