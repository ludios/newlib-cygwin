/* The locks of a process that calls exec() with a Windows program  */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/file.h>
#include <sys/wait.h>
#include <unistd.h>

static int
try (int posix)
{
  struct flock fl = { .l_type = F_WRLCK, .l_whence = SEEK_SET };
  int fd = open ("execnative.lock", O_RDWR);
  int r = posix ? fcntl (fd, F_SETLK, &fl) : flock (fd, LOCK_EX | LOCK_NB);
  close (fd);
  return r;
}

int
main (void)
{
  struct flock fl = { .l_type = F_WRLCK, .l_whence = SEEK_SET };
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int posix = 0; posix < 2; posix++)
    {
      int p[2];
      char c;
      pipe (p);
      pid_t pid = fork ();
      if (pid == 0)
	{
	  int fd = open ("execnative.lock", O_RDWR | O_CREAT, 0600);
	  int r = posix ? fcntl (fd, F_SETLK, &fl) : flock (fd, LOCK_EX);
	  write (p[1], "x", 1);
	  usleep (500000);
	  freopen ("/dev/null", "w", stdout);
#ifdef __CYGWIN__
	  execl ("/cygdrive/c/windows/system32/ping.exe", "ping", "-n", "5", "127.0.0.1", NULL);
#else
	  execlp ("sleep", "sleep", "4", NULL);
#endif
	  _exit (1);
	}
      read (p[0], &c, 1);
      int before = try (posix);
      sleep (2);
      int after = try (posix), ended = waitpid (pid, NULL, WNOHANG) == pid;
      printf ("%s %s: before exec(): %s, after: %s, expected locked, locked%s\n",
	      before && after ? "ok " : "BUG", posix ? "fcntl()" : "flock()",
	      before ? "locked" : "free", after ? "locked" : "free", ended ? " (the program has ended)" : "");
      kill (pid, SIGKILL);
      waitpid (pid, NULL, 0);
    }
  unlink ("execnative.lock");
}
