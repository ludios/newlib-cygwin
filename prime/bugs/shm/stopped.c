/* If cygserver was stopped, fork() succeeds, but the child crashes when it uses the shared memory. */
#include "server.h"
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  start_server (NULL);
  int id = shmget (IPC_PRIVATE, 65536, IPC_CREAT | 0600);
  volatile char *p = shmat (id, NULL, 0);
  p[0] = 'x';
  stop_server ();
  int st;
  pid_t pid = fork ();
  if (pid == 0) _exit (p[0] == 'x' ? 0 : 1);
  waitpid (pid, &st, 0);
  printf ("%s: child that reads the shared memory after cygserver was stopped: wait status 0x%x; expected 0\n", st ? "BUG" : "ok", st);
  return 0;
}
