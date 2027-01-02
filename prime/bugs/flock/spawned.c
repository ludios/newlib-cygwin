/* A process with an fcntl() lock on a descriptor with O_CLOEXEC starts another
   program.  Does it still have the lock afterwards?  */
#include <errno.h>
#include <fcntl.h>
#include <process.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;

/* What does another process see?  */
static int
locked (void)
{
  int status;
  pid_t pid = fork ();
  if (pid == 0)
    {
      struct flock fl = { .l_type = F_WRLCK, .l_whence = SEEK_SET };
      int fd = open ("spawned.lock", O_RDWR);
      _exit (fcntl (fd, F_SETLK, &fl) == -1);
    }
  waitpid (pid, &status, 0);
  return WEXITSTATUS (status);
}

static void
test (const char *what, int flags)
{
  int fd = open ("spawned.lock", O_RDWR | O_CREAT | flags, 0600);
  struct flock fl = { .l_type = F_WRLCK, .l_whence = SEEK_SET };
  if (fcntl (fd, F_SETLK, &fl))
    perror ("fcntl");
  int before = locked ();
  char *argv[] = { "true", NULL };
  if (!strcmp (what, "system()"))
    system ("true");
  else if (!strcmp (what, "popen()"))
    pclose (popen ("true", "r"));
  else if (!strcmp (what, "posix_spawn()"))
    {
      pid_t pid;
      posix_spawn (&pid, "/bin/true", NULL, NULL, argv, environ);
      waitpid (pid, NULL, 0);
    }
  else if (!strcmp (what, "spawnv()"))
    spawnv (_P_WAIT, "/bin/true", (const char *const *) argv);
  else
    {
      pid_t pid = fork ();
      if (!pid)
	{
	  execv ("/bin/true", argv);
	  _exit (1);
	}
      waitpid (pid, NULL, 0);
    }
  int after = locked ();
  printf ("%s %s, %s: locked before: %d, after: %d, expected: 1 and 1\n",
	  before && after ? "ok " : "BUG", what,
	  flags ? "O_CLOEXEC" : "0", before, after);
  close (fd);
}

int
main (void)
{
  static const char *const ways[] = { "system()", "popen()", "posix_spawn()", "spawnv()", "fork() and exec()" };
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int i = 0; i < 5; i++)
    {
      test (ways[i], 0);
      test (ways[i], O_CLOEXEC);
    }
  unlink ("spawned.lock");
}
