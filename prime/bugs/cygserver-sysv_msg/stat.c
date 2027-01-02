/* msgctl (IPC_STAT) of a queue that is being removed must fail with EINVAL, or
   return what it was before. */
#include "server.h"
#include <sys/mman.h>
int
main (void)
{
  start_server ();
  volatile int *id = mmap (NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  volatile int *bad = id + 1, *count = id + 10, *seq = id + 2;
  time_t end = time (NULL) + 20;
  pid_t pid[4];
  *id = msgget (IPC_PRIVATE, 0600);
  for (int i = 0; i < 4; i++)
    if (!(pid[i] = fork ()))
      {
	while (time (NULL) < end)
	  {
	    struct msqid_ds ds;
	    int n = *id;
	    if (!msgctl (n, IPC_STAT, &ds))
	      {
		count[i]++;
#ifdef __CYGWIN__
		if (ds.msg_perm.seq != (n >> 16))
		  __sync_fetch_and_add (seq, 1);
#endif
		if (ds.msg_qbytes == 0)
		  __sync_fetch_and_add (bad, 1);
	      }
	  }
	_exit (0);
      }
  int rounds = 0;
  for (; time (NULL) < end; rounds++)
    {
      int old = *id;
      if (rounds & 1) usleep (1);
      msgctl (old, IPC_RMID, NULL);
      *id = msgget (IPC_PRIVATE, 0600);
    }
  for (int i = 0; i < 4; i++)
    waitpid (pid[i], NULL, 0);
  msgctl (*id, IPC_RMID, NULL);
  printf ("%s: of %d calls of msgctl (IPC_STAT) that succeeded, %d returned the data of a removed queue, and %d those of another queue, expected 0 (%d queues)\n",
	  *bad || *seq ? "BUG" : "ok", count[0] + count[1] + count[2] + count[3], *bad, *seq, rounds);
  stop_server ();
}
