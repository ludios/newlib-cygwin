/* msgrcv() must return -1 and set errno if it fails. */
#include "server.h"
struct m { long type; char text[8]; };
static int bad;
static void
check (const char *what, ssize_t ret, int err, int want)
{
  int wrong = ret != -1 || err != want;
  bad += wrong;
  printf ("%s: msgrcv() %s: returned %zd, errno %d, expected -1, %d (%s)\n",
	  wrong ? "BUG" : "ok", what, ret, err, want, strerror (want));
}
static void nothing (int sig) {}
int
main (void)
{
  start_server ();
  struct sigaction sa = { .sa_handler = nothing };
  sigaction (SIGALRM, &sa, NULL);
  int id = msgget (IPC_PRIVATE, 0600);
  struct m m = { 1, "1234567" };
  ssize_t n;
  errno = 0;
  n = msgrcv (id, &m, 8, 0, IPC_NOWAIT);
  check ("of an empty queue with IPC_NOWAIT", n, errno, ENOMSG);
  msgsnd (id, &m, 8, 0);
  errno = 0;
  n = msgrcv (id, &m, 4, 0, IPC_NOWAIT);
  check ("of a message that is too long", n, errno, E2BIG);
  msgrcv (id, &m, 8, 0, IPC_NOWAIT);
  alarm (1);
  errno = 0;
  n = msgrcv (id, &m, 8, 0, 0);
  check ("interrupted by a signal", n, errno, EINTR);
  msgctl (id, IPC_RMID, NULL);
  errno = 0;
  n = msgrcv (id, &m, 8, 0, IPC_NOWAIT);
  check ("of a removed queue", n, errno, EINVAL);
  stop_server ();
}
