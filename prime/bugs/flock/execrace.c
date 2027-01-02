/* A process keeps its fcntl() lock when it calls exec(), so nobody else can
   get it meanwhile.  */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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

enum { EXECS = 10 };

int
main (int argc, char **argv)
{
  struct flock fl = { .l_type = F_WRLCK, .l_whence = SEEK_SET };
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1)	/* after exec() */
    {
      int n = atoi (argv[1]);
      if (n == 0)
	{
	  write (atoi (argv[2]), "E", 1);	/* The lock's owner ends.  */
	  _exit (0);
	}
      char s[20];
      sprintf (s, "%d", n - 1);
      execl ("/proc/self/exe", argv[0], s, argv[2], NULL);
      _exit (1);
    }
  int p[2], rounds = 0, early = 0;
  char c;
  for (double end = now () + 40; now () < end;)
    {
      pipe (p);
      if (fork () == 0)
	{
	  int fd = open ("execrace.lock", O_RDWR | O_CREAT, 0600);
	  fcntl (fd, F_SETLK, &fl);
	  write (p[1], "x", 1);
	  usleep (100000);
	  char s[20], t[20];
	  sprintf (s, "%d", EXECS);
	  sprintf (t, "%d", p[1]);
	  execl ("/proc/self/exe", argv[0], s, t, NULL);
	  _exit (1);
	}
      read (p[0], &c, 1);
      if (fork () == 0)
	{
	  int fd = open ("execrace.lock", O_RDWR | O_CREAT, 0600);
	  if (fcntl (fd, F_SETLKW, &fl) == 0)
	    write (p[1], "W", 1);	/* The waiter has the lock.  */
	  _exit (0);
	}
      read (p[0], &c, 1);
      rounds++;
      early += c == 'W';
      while (wait (NULL) > 0);
      close (p[0]);
      close (p[1]);
    }
  printf ("%s in %d of %d rounds of %d calls of exec(), another process got the lock before its owner ended, expected 0\n",
	  early ? "BUG" : "ok ", early, rounds, EXECS);
  unlink ("execrace.lock");
}
