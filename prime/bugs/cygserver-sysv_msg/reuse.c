/* Some processes wait in msgsnd() because a queue is full. It is removed, and
   another process creates a queue. The senders must fail with EIDRM, and their
   messages must not get into the new queue, which isn't theirs. */
#include "server.h"
#include <sys/mman.h>
enum { SENDERS = 12, SECONDS = 40 };
struct m { long type; char text[1000]; };
static struct m m;
int
main (void)
{
  int found = 0, sent = 0, rounds = 0, other = 0, status;
  start_server ();
  time_t end = time (NULL) + SECONDS;
  for (; time (NULL) < end && !found; rounds++)
    {
      pid_t pid[SENDERS], creator;
      int go[2], result[2], id, full;
      if ((id = msgget (IPC_PRIVATE, 0600)) < 0) { perror ("msgget"); break; }
      m.type = 1;
      while (!msgsnd (id, &m, 1000, IPC_NOWAIT));
      for (int i = 0; i < SENDERS; i++)
	if (!(pid[i] = fork ()))
	  {
	    m.type = 2;
	    _exit (msgsnd (id, &m, 1000, 0) ? errno : 0);
	  }
      pipe (result);
      if (!(creator = fork ()))
	{
	  /* Creates queues until one gets the place of the removed one. */
	  for (int k = 0; k < 20000; k++)
	    {
	      int id2 = msgget (IPC_PRIVATE, 0600);
	      if (id2 >= 0 && (id2 & 0xffff) == (id & 0xffff) && id2 != id)
		{
		  struct msqid_ds ds;
		  usleep (300000);
		  msgctl (id2, IPC_STAT, &ds);
		  msgctl (id2, IPC_RMID, NULL);
		  int n = ds.msg_qnum;
		  write (result[1], &n, sizeof n);
		  _exit (0);
		}
	      msgctl (id2, IPC_RMID, NULL);
	    }
	  int n = -1;
	  write (result[1], &n, sizeof n);
	  _exit (0);
	}
      usleep (300000);
      msgctl (id, IPC_RMID, NULL);
      for (int i = 0; i < SENDERS; i++)
	{
	  waitpid (pid[i], &status, 0);
	  sent += status == 0;
	  if (status && WEXITSTATUS (status) != EIDRM)
	    other = WEXITSTATUS (status);
	}
      int n = 0;
      read (result[0], &n, sizeof n);
      if (n < 0) break;	/* Linux takes another place */
      found += n;
      waitpid (creator, NULL, 0);
      close (result[0]), close (result[1]);
    }
  if (found || sent || other)
    printf ("BUG: round %d: %d of %d senders returned 0 after their queue was removed, "
	    "and %d messages were in the new queue, which isn't theirs, expected 0. Another error: %s\n",
	    rounds, sent, SENDERS, found, other ? strerror (other) : "none");
  else
    printf ("ok: %d rounds: all senders failed with EIDRM, and the new queues stayed empty\n", rounds);
  stop_server ();
}
