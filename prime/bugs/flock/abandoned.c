/* A process that has a lock gets killed while two others wait for it.  */
#include <errno.h>
#include <windows.h>
#include <sys/cygwin.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/wait.h>
#include <unistd.h>

static const char name[] = "abandoned.lock";

static int
lock (int fd, int posix)
{
  struct flock fl = { .l_type = F_WRLCK, .l_whence = SEEK_SET };
  return posix ? fcntl (fd, F_SETLKW, &fl) : flock (fd, LOCK_EX);
}

static pid_t
waiter (int posix)
{
  pid_t pid = fork ();
  if (pid == 0)
    {
      int fd = open (name, O_RDWR);
      if (lock (fd, posix))
	_exit (1);
      _exit (0);
    }
  return pid;
}

static void
test (int posix, int sig, int waiters)
{
  int p[2];
  char c;
  pid_t pids[4];
  pipe (p);
  pid_t holder = fork ();
  if (holder == 0)
    {
      int fd = open (name, O_RDWR | O_CREAT, 0600);
      lock (fd, posix);
      write (p[1], "x", 1);
      for (;;)
	pause ();
    }
  read (p[0], &c, 1);
  close (p[0]);
  close (p[1]);
  for (int i = 0; i < waiters; i++)
    pids[i] = waiter (posix);
  sleep (1);
  if (sig)
    kill (holder, sig);
  else
    {
      HANDLE h = OpenProcess (PROCESS_TERMINATE, FALSE,
			      cygwin_internal (CW_CYGWIN_PID_TO_WINPID, holder));
      if (!TerminateProcess (h, 1))
	printf ("TerminateProcess: %d\n", GetLastError ());
      CloseHandle (h);
    }
  waitpid (holder, NULL, 0);
  int got = 0;
  for (int t = 0; t < 50 && got < waiters; t++)
    {
      usleep (100000);
      for (int i = 0; i < waiters; i++)
	if (pids[i] && waitpid (pids[i], NULL, WNOHANG) == pids[i])
	  {
	    pids[i] = 0;
	    got++;
	  }
    }
  printf ("%s %s, %s, %d waiters: %d of them got the lock within 5 s after the holder's end, expected %d\n",
	  got == waiters ? "ok " : "BUG", posix ? "fcntl" : "flock",
	  sig ? "SIGKILL" : "TerminateProcess ()", waiters, got, waiters);
  for (int i = 0; i < waiters; i++)
    if (pids[i])
      {
	kill (pids[i], SIGKILL);
	waitpid (pids[i], NULL, 0);
      }
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int posix = 0; posix < 2; posix++)
    for (int waiters = 1; waiters < 4; waiters++)
      {
	test (posix, SIGKILL, waiters);
	test (posix, 0, waiters);
      }
  unlink (name);
}
