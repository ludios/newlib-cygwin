/* fcntl (F_SETLKW) waits for an OFD lock that a child has inherited, after the
   process that took it has ended.  How much CPU time does that take?  */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#ifndef F_OFD_SETLK
#define F_OFD_SETLK 16
#endif

int
main (void)
{
  struct flock fl = { .l_type = F_WRLCK, .l_whence = SEEK_SET };
  setvbuf (stdout, NULL, _IONBF, 0);
  int p[2];
  char c;
  pipe (p);
  if (fork () == 0)
    {
      int fd = open ("cpu.lock", O_RDWR | O_CREAT, 0600);
      if (fcntl (fd, F_OFD_SETLK, &fl))
	perror ("F_OFD_SETLK");
      if (fork () == 0)
	{
	  write (p[1], "x", 1);
	  sleep (3);
	}
      _exit (0);
    }
  wait (NULL);
  read (p[0], &c, 1);
  int fd = open ("cpu.lock", O_RDWR);
  fl = (struct flock) { .l_type = F_WRLCK, .l_whence = SEEK_SET };
  int res = fcntl (fd, F_SETLKW, &fl);
  struct rusage ru;
  getrusage (RUSAGE_SELF, &ru);
  double t = ru.ru_utime.tv_sec + ru.ru_stime.tv_sec + (ru.ru_utime.tv_usec + ru.ru_stime.tv_usec) / 1e6;
  printf ("%s fcntl (F_SETLKW) returned %d after about 3 s, and used %.2f s of CPU time, expected almost none\n",
	  t > 0.5 ? "BUG" : "ok ", res, t);
  unlink ("cpu.lock");
}
