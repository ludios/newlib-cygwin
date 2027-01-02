/* msgsnd() and msgctl (IPC_SET) with an invalid pointer */
#include "server.h"
int
main (void)
{
  start_server ();
  int id = msgget (IPC_PRIVATE, 0600);
  void *volatile nowhere = NULL;
  for (int i = 0; i < 2; i++)
    {
      errno = 0;
      int r = i ? msgctl (id, IPC_SET, nowhere) : msgsnd (id, nowhere, 1, IPC_NOWAIT);
      printf ("%s: %s with a NULL pointer returned %d, errno %d (%s), expected -1, %d (%s)\n",
	      r == -1 && errno == EFAULT ? "ok" : "BUG", i ? "msgctl (IPC_SET)" : "msgsnd()",
	      r, errno, strerror (errno), EFAULT, strerror (EFAULT));
    }
  msgctl (id, IPC_RMID, NULL);
  stop_server ();
}
