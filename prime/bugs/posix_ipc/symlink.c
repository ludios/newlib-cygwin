/* Everybody can make symlinks in /dev/shm. shm_open () and sem_open () must
   not follow them. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <semaphore.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

int
main (void)
{
  char cwd[1000], file[1100];
  struct stat st;
  setvbuf (stdout, NULL, _IONBF, 0);
  getcwd (cwd, sizeof cwd);
  snprintf (file, sizeof file, "%s/symlink.tmp", cwd);
  int fd = open (file, O_CREAT | O_TRUNC | O_RDWR, 0600);
  write (fd, "important", 9);
  unlink ("/dev/shm/wb-symlink");
  symlink (file, "/dev/shm/wb-symlink");
  errno = 0;
  int r = shm_open ("/wb-symlink", O_CREAT | O_TRUNC | O_RDWR, 0600);
  int e = errno;
  fstat (fd, &st);
  printf ("%s: shm_open() of a symlink returned %d (%s), and the file it refers to has %d bytes, expected -1, ELOOP and 9\n",
	  r == -1 && st.st_size == 9 ? "ok" : "BUG", r, strerror (e), (int) st.st_size);
  unlink ("/dev/shm/wb-symlink");
  unlink (file);

  unlink ("/dev/shm/sem.wb-symlink");
  symlink (file, "/dev/shm/sem.wb-symlink");
  int status;
  pid_t pid = fork ();
  if (!pid)
    {
      sem_t *s = sem_open ("/wb-symlink", O_CREAT, 0600, 1);
      _exit (s == SEM_FAILED ? errno : 0);
    }
  int i;
  for (i = 0; i < 50 && !waitpid (pid, &status, WNOHANG); i++)
    usleep (100000);
  if (i == 50)
    {
      printf ("BUG: sem_open(O_CREAT) of a dangling symlink still runs after 5 s, expected ELOOP at once\n");
      kill (pid, SIGKILL);
      for (i = 0; i < 30 && !waitpid (pid, &status, WNOHANG); i++)
	usleep (100000);
      printf ("%s: 3 s after SIGKILL, the process %s\n", i == 30 ? "BUG" : "ok",
	      i == 30 ? "still runs" : "has ended");
      unlink ("/dev/shm/sem.wb-symlink");
      waitpid (pid, &status, 0);
    }
  else
    printf ("%s: sem_open(O_CREAT) of a dangling symlink: %s, expected ELOOP\n",
	    WEXITSTATUS (status) ? "ok" : "BUG", strerror (WEXITSTATUS (status)));
  unlink ("/dev/shm/sem.wb-symlink");
  unlink (file);
  return 0;
}
