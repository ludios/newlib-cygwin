/* The usual way to have a lock file that gets deleted: open(), flock(), then
   check that the file is still the one with that name, or try again.  Only one
   process at a time may be in the critical section.  */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>

static const char name[] = "lockfile.lock";

static double
now (void)
{
  struct timeval tv;
  gettimeofday (&tv, NULL);
  return tv.tv_sec + tv.tv_usec / 1e6;
}

static struct { volatile int inside, rounds, collisions, errors; } *shared;

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  double seconds = argc > 1 ? atof (argv[1]) : 20;
  shared = mmap (NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  for (int i = 0; i < 4; i++)
    if (fork () == 0)
      {
	for (double end = now () + seconds; now () < end;)
	  {
	    struct stat a, b;
	    int fd = open (name, O_RDWR | O_CREAT, 0600);
	    if (fd < 0)
	      {
		__sync_fetch_and_add (&shared->errors, 1);
		continue;
	      }
	    flock (fd, LOCK_EX);
	    if (fstat (fd, &a) == 0 && stat (name, &b) == 0
		&& a.st_dev == b.st_dev && a.st_ino == b.st_ino)
	      {
		if (__sync_fetch_and_add (&shared->inside, 1))
		  __sync_fetch_and_add (&shared->collisions, 1);
		usleep (1000);
		__sync_fetch_and_add (&shared->rounds, 1);
		__sync_fetch_and_sub (&shared->inside, 1);
		unlink (name);
	      }
	    close (fd);
	  }
	_exit (0);
      }
  while (wait (NULL) > 0);
  printf ("%s in %d of %d rounds, another process was in the critical section, too, expected 0 (open() failed %d times)\n",
	  shared->collisions ? "BUG" : "ok ", shared->collisions, shared->rounds, shared->errors);
  unlink (name);
}
