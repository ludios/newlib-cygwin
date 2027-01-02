/* A process that may not read a segment gets a handle from shmget() with which it can. */
#include "server.h"
#include "sections.h"
#define SIZE 0x1230000
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  start_server (NULL);
  int go[2], back[2];
  pipe (go); pipe (back);
  pid_t pid = fork ();
  if (pid == 0)
    {
      int id; HANDLE h = NULL;
      read (go[0], &id, sizeof id);
      void *p = shmat (id, NULL, SHM_RDONLY);
      int e = errno;
      printf ("shmat (id, NULL, SHM_RDONLY) = %p, errno %d (%d is EACCES)\n", p, e, EACCES);
      int n = sections (SIZE, &h);
      char *q = n ? MapViewOfFile (h, FILE_MAP_ALL_ACCESS, 0, 0, 0) : NULL;
      printf ("%s: a process without permission has %d handles to the segment; what it reads with one: '%s'; expected: none\n", q ? "BUG" : "ok", n, q ? q : "");
      _exit (0);
    }
  key_t key = 0x5ec2e7;
  int id = shmget (key, SIZE, IPC_CREAT | 0600);
  char *p = shmat (id, NULL, 0);
  strcpy (p, "secret");
  struct shmid_ds ds;
  shmctl (id, IPC_STAT, &ds);
  ds.shm_perm.mode = 0;		/* nobody may read or write, not even the owner */
  shmctl (id, IPC_SET, &ds);
  write (go[1], &id, sizeof id);
  waitpid (pid, NULL, 0);
  shmctl (id, IPC_RMID, 0);
  stop_server ();
  return 0;
}
