/* fork() with an attached segment, after cygserver was restarted: crashes the new cygserver. */
#include "server.h"
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  start_server (NULL);
  int id = shmget (IPC_PRIVATE, 65536, IPC_CREAT | 0600);
  volatile char *p = shmat (id, NULL, 0);
  p[0] = 'x';
  stop_server ();
  server = fork ();
  if (server == 0) { execl ("/usr/sbin/cygserver", "cygserver", "-E", "-Y", NULL); _exit (127); }
  sleep (3);
  if (server_died ()) { printf ("can't restart cygserver\n"); return 3; }
  int st;
  pid_t pid = fork ();
  if (pid == 0) _exit (p[0] == 'x' ? 0 : 1);
  waitpid (pid, &st, 0);
  sleep (1);
  int died = server_died ();
  printf ("%s: after fork(), the restarted cygserver %s (wait status 0x%x); the child's status: 0x%x; expected: still runs, 0\n", died || st ? "BUG" : "ok", died ? "died" : "runs", died, st);
  stop_server ();
  return 0;
}
