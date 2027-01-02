/* A child that only ends mustn't end the fcntl() lock of its parent.  */
#include <errno.h>
#include <fcntl.h>
#include <pty.h>
#include <stdio.h>
#include <string.h>
#include <sys/file.h>
#include <sys/wait.h>
#include <unistd.h>

static void
test (int fd, const char *name)
{
  struct flock fl = { .l_type = F_WRLCK, .l_whence = SEEK_SET };
  int p[2], q[2], got;
  char c;
  pipe (p);
  pipe (q);
  /* This one has only its own descriptor.  */
  pid_t observer = fork ();
  if (observer == 0)
    {
      close (fd);
      fd = open (name, O_RDWR | O_NOCTTY);
      while (read (p[0], &c, 1) == 1 && c == 'x')
	{
	  got = fcntl (fd, F_SETLK, &fl) == -1;
	  write (q[1], &got, sizeof got);
	}
      _exit (0);
    }
  if (fcntl (fd, F_SETLK, &fl))
    perror ("F_SETLK");
  int before, after;
  write (p[1], "x", 1);
  read (q[0], &before, sizeof before);
  pid_t pid = fork ();
  if (pid == 0)
    _exit (0);
  waitpid (pid, NULL, 0);
  write (p[1], "x", 1);
  read (q[0], &after, sizeof after);
  printf ("%s %s: locked before fork(): %d, after the child's end: %d, expected 1 and 1\n",
	  before && after ? "ok " : "BUG", name, before, after);
  write (p[1], "q", 1);
  waitpid (observer, NULL, 0);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int master, slave;
  char name[100];
  test (open ("ttychild.lock", O_RDWR | O_CREAT, 0600), "ttychild.lock");
  unlink ("ttychild.lock");
  openpty (&master, &slave, name, NULL, NULL);
  test (slave, name);
}
