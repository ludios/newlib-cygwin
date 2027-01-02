/* How much memory of Cygwin's heap do failed calls of fcntl (F_OFD_SETLKW)
   keep?  */
#include <windows.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#ifndef F_OFD_SETLK
#define F_OFD_SETLKW 17
#endif

static int
lock (int fd, int cmd, off_t start)
{
  struct flock fl = { .l_type = F_WRLCK, .l_whence = SEEK_SET, .l_start = start, .l_len = 1 };
  return fcntl (fd, cmd, &fl);
}

/* The cygheap is at 0x800000000.  */
static size_t
heap (void)
{
  MEMORY_BASIC_INFORMATION m;
  size_t size = 0;
  for (char *p = (char *) 0x800000000; VirtualQuery (p, &m, sizeof m)
				       && m.State != MEM_FREE; p = (char *) m.BaseAddress + m.RegionSize)
    if (m.State == MEM_COMMIT)
      size += m.RegionSize;
  return size;
}

static void
nothing (int sig)
{
}

int
main (void)
{
  enum { CALLS = 100000 };
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("leak.lock", O_RDWR | O_CREAT, 0600);
  int other = open ("leak.lock", O_RDWR);
  lock (other, F_OFD_SETLKW, 1);
  lock (fd, F_OFD_SETLKW, 0);
  pid_t pid = fork ();
  if (pid == 0)
    {
      /* While somebody waits for a lock of the parent, its own calls that
	 would have to wait fail with EDEADLK.  */
      int third = open ("leak.lock", O_RDWR);
      while (lock (third, F_OFD_SETLKW, 1) == -1 && errno == EDEADLK)
	;
      _exit (0);
    }
  struct sigaction sa = { .sa_handler = nothing };
  sigaction (SIGALRM, &sa, NULL);
  int failed = 0;
  do
    alarm (1);
  while (lock (fd, F_OFD_SETLKW, 1) == 0 || errno != EDEADLK);
  alarm (0);
  size_t before = heap ();
  for (int i = 0; i < CALLS; i++)
    failed += lock (fd, F_OFD_SETLKW, 1) == -1 && errno == EDEADLK;
  size_t after = heap ();
  printf ("%s %d calls failed with EDEADLK, Cygwin's heap grew by %zd bytes, expected 0\n",
	  failed < CALLS ? "?" : after - before > 100 * CALLS / 4 ? "BUG" : "ok ",
	  failed, after - before);
  kill (pid, 9);
  unlink ("leak.lock");
}
