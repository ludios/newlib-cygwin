/* shmdt() of an address that isn't attached returns 0. */
#include "server.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  start_server (NULL);
  int id = shmget (IPC_PRIVATE, 65536, IPC_CREAT | 0600);
  char *p = shmat (id, NULL, 0);
  errno = 0;
  int r = shmdt (p + 4096), e = errno;
  printf ("%s: shmdt (wrong address) = %d, errno %d; expected -1, %d\n", r == -1 && e == EINVAL ? "ok" : "BUG", r, e, EINVAL);
  shmdt (p);
  errno = 0;
  r = shmdt (p), e = errno;
  printf ("%s: shmdt() of the same address again = %d, errno %d; expected -1, %d\n", r == -1 && e == EINVAL ? "ok" : "BUG", r, e, EINVAL);
  shmctl (id, IPC_RMID, 0);
  stop_server ();
  return 0;
}
