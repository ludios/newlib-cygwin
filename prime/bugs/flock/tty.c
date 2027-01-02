/* A flock() lock on a terminal ends when its descriptor is closed.  */
#include <errno.h>
#include <fcntl.h>
#include <pty.h>
#include <stdio.h>
#include <string.h>
#include <sys/file.h>
#include <sys/wait.h>
#include <unistd.h>

static int
locked (const char *name, int posix)
{
  int status;
  pid_t pid = fork ();
  if (pid == 0)
    {
      struct flock fl = { .l_type = F_WRLCK, .l_whence = SEEK_SET };
      int fd = open (name, O_RDWR | O_NOCTTY);
      if (fd < 0)
	perror (name);
      int r = posix ? fcntl (fd, F_SETLK, &fl) : flock (fd, LOCK_EX | LOCK_NB);
      if (r == -1 && errno != EAGAIN && errno != EACCES)
	perror ("lock");
      _exit (r == -1);
    }
  waitpid (pid, &status, 0);
  return WEXITSTATUS (status);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int master, slave;
  char name[100];
  openpty (&master, &slave, name, NULL, NULL);
  for (int posix = 0; posix < 2; posix++)
    {
      struct flock fl = { .l_type = F_WRLCK, .l_whence = SEEK_SET };
      int fd = open (name, O_RDWR | O_NOCTTY);
      int r = posix ? fcntl (fd, F_SETLK, &fl) : flock (fd, LOCK_EX);
      if (r)
	perror ("lock");
      int before = locked (name, posix);
      close (fd);
      int after = locked (name, posix);
      printf ("%s %s on %s: locked before close(): %d, after: %d, expected 1 and 0\n",
	      before && !after ? "ok " : "BUG", posix ? "fcntl()" : "flock()", name, before, after);
    }
}
