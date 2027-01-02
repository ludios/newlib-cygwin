/* With a larger kern.ipc.msgmnb alone, as cygserver.conf allows, a message that
   fits into the queue, but not into all segments, can never be sent. */
#include "server.h"
struct m { long type; char text[60000]; };
static struct m m = { 1 };
static void nothing (int sig) {}
int
main (void)
{
#ifdef __CYGWIN__
  server_config = "kern.ipc.msgmnb 65535\n";
  int size = 20000;
#else
  int size = 50000;
#endif
  start_server ();
  struct sigaction sa = { .sa_handler = nothing };
  sigaction (SIGALRM, &sa, NULL);
  int id = msgget (IPC_PRIVATE, 0600);
  struct msqid_ds ds;
  msgctl (id, IPC_STAT, &ds);
  errno = 0;
  int r = msgsnd (id, &m, size, IPC_NOWAIT);
  printf ("msg_qbytes %ld, IPC_NOWAIT: %d, %s\n", (long) ds.msg_qbytes, r, strerror (errno));
  alarm (5);
  errno = 0;
  r = msgsnd (id, &m, size, 0);
  printf ("%s: msgsnd() of %d bytes into an empty queue returned %d, %s, expected -1, Invalid argument\n",
	  r == -1 && errno == EINVAL ? "ok" : "BUG", size, r,
	  errno == EINTR ? "after waiting until a signal came" : strerror (errno));
  msgctl (id, IPC_RMID, NULL);
  stop_server ();
}
