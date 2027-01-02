/* With kern.ipc.shm_allow_removed, shmat() of a removed segment in a process that doesn't know it yet hangs. */
#include "server.h"
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1)
    {
      errno = 0;
      void *p = shmat (atoi (argv[1]), NULL, 0);
      int e = errno;
      printf ("%s: shmat() of a removed segment that is still attached elsewhere = %p, errno %d; expected success\n", p == (void *) -1 ? "BUG" : "ok", p, e);
      return 0;
    }
  FILE *f = fopen ("/tmp/shm.conf", "w");
  fputs ("kern.ipc.shm_allow_removed yes\n", f);
  fclose (f);
  start_server ("/tmp/shm.conf");
  int id = shmget (IPC_PRIVATE, 65536, IPC_CREAT | 0600);
  void *p = shmat (id, NULL, 0);
  shmctl (id, IPC_RMID, 0);
  pid_t pid = fork ();
  if (pid == 0)
    {
      char a[20];
      sprintf (a, "%d", id);
      execl ("/proc/self/exe", argv[0], a, NULL);
      _exit (1);
    }
  int i;
  for (i = 0; i < 50 && waitpid (pid, NULL, WNOHANG) == 0; i++)
    usleep (100000);
  if (i == 50)
    {
      printf ("BUG: shmat() of a removed segment that is still attached elsewhere hasn't returned after 5 s; expected: at once\n");
      char cmd[50];
      sprintf (cmd, "/bin/kill -f %d", pid); system (cmd);
      waitpid (pid, NULL, 0);
    }
  shmdt (p);
  stop_server ();
  return 0;
}
