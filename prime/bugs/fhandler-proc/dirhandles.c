/* A DIR of /proc keeps handles and mapped memory of each process.  So fork()
   breaks it, and closedir() in the child closes other handles of the child.
   And processes that have ended still seem to exist as long as it is open.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <signal.h>
#include <sys/wait.h>
#include <sys/stat.h>

#define OTHERS 5
#define PIPES 100

static void
in_child (DIR *d)
{
  int n = 0, broken = 0, p[PIPES][2];
  struct dirent *e;
  errno = 0;
  while ((e = readdir (d)))
    if (e->d_name[0] >= '0' && e->d_name[0] <= '9')
      n++;
  printf ("%s: readdir() in the child returns %d processes, then errno %d (%s), expected at least %d and 0\n",
	  n > OTHERS ? "ok" : "BUG", n, errno, strerror (errno), OTHERS + 1);
  for (int i = 0; i < PIPES; i++)
    if (pipe (p[i]))
      perror ("pipe");
  signal (SIGPIPE, SIG_IGN);
  closedir (d);
  for (int i = 0; i < PIPES; i++)
    {
      char c = 0;
      fcntl (p[i][0], F_SETFL, O_NONBLOCK);
      errno = 0;
      if (write (p[i][1], "x", 1) != 1 || read (p[i][0], &c, 1) != 1 || c != 'x')
	{
	  broken++;
	  printf ("pipe %d: %s\n", i, strerror (errno));
	}
    }
  printf ("%s: closedir() in the child broke %d of its %d pipes, expected 0\n",
	  broken ? "BUG" : "ok", broken, PIPES);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t other[OTHERS], orphan;
  int p[2];
  for (int i = 0; i < OTHERS; i++)
    if (!(other[i] = fork ()))
      {
	sleep (25);
	_exit (0);
      }
  /* a process without a parent, such as a daemon */
  pipe (p);
  if (!fork ())
    {
      if (!(orphan = fork ()))
	{
	  sleep (25);
	  _exit (0);
	}
      write (p[1], &orphan, sizeof orphan);
      _exit (0);
    }
  wait (NULL);
  read (p[0], &orphan, sizeof orphan);
  sleep (1);

  DIR *d = opendir ("/proc");
  readdir (d);
  pid_t child = fork ();
  if (!child)
    {
      in_child (d);
      _exit (0);
    }
  int status;
  waitpid (child, &status, 0);
  if (status)
    printf ("BUG: the child's status is %#x, expected 0\n", status);

  kill (orphan, SIGKILL);
  sleep (3);
  int r = kill (orphan, 0);
  printf ("%s: 3 s after the death of a daemon, kill (pid, 0) returns %d, expected -1 and ESRCH\n", r ? "ok" : "BUG", r);
  closedir (d);
  r = kill (orphan, 0);
  printf ("%s: after closedir(), it returns %d, expected -1\n", r ? "ok" : "BUG", r);
  for (int i = 0; i < OTHERS; i++)
    kill (other[i], SIGKILL);
}
