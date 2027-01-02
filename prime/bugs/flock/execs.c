/* A process with an fcntl() lock on a file calls exec() while its child locks
   and unlocks other parts of this file with flock().  */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>

static double
now (void)
{
  struct timeval tv;
  gettimeofday (&tv, NULL);
  return tv.tv_sec + tv.tv_usec / 1e6;
}

enum { EXECS = 20 };

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1)	/* after exec() */
    {
      int n = atoi (argv[1]);
      write (atoi (argv[2]), &n, sizeof n);
      if (n == EXECS)
	_exit (0);
      char s[20];
      sprintf (s, "%d", n + 1);
      execl ("/proc/self/exe", argv[0], s, argv[2], NULL);
      _exit (1);
    }
  int p[2], n, last = 0;
  pipe (p);
  pid_t pid = fork ();
  if (pid == 0)
    {
      close (p[0]);
      int fd = open ("execs.lock", O_RDWR | O_CREAT, 0600);
      struct flock fl = { .l_type = F_WRLCK, .l_whence = SEEK_SET, .l_len = 1 };
      fcntl (fd, F_SETLK, &fl);
      pid_t parent = getpid ();
      if (fork () == 0)
	{
	  close (p[1]);
	  close (fd);
	  fd = open ("execs.lock", O_RDWR | O_CREAT, 0600);
	  for (double end = now () + 15; now () < end && getppid () == parent;)
	    {
	      flock (fd, LOCK_EX);
	      flock (fd, LOCK_UN);
	    }
	  _exit (0);
	}
      char s[20];
      sprintf (s, "%d", p[1]);
      execl ("/proc/self/exe", argv[0], "1", s, NULL);
      perror ("execl");
      _exit (1);
    }
  close (p[1]);
  signal (SIGALRM, (void (*) (int)) _exit);
  double start = now ();
  fcntl (p[0], F_SETFL, O_NONBLOCK);
  while (last < EXECS && now () - start < 20)
    {
      if (read (p[0], &n, sizeof n) == sizeof n)
	last = n;
      else
	usleep (10000);
    }
  printf ("%s %d of %d programs started within %.0f s, expected all\n",
	  last == EXECS ? "ok " : "BUG", last, EXECS, now () - start);
  kill (pid, SIGKILL);
  unlink ("execs.lock");
}
