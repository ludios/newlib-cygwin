// A process that isn't a session leader and has no controlling terminal opens a new terminal.
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile int hup, intr;
static void handler (int sig) { if (sig == SIGHUP) hup++; else intr++; }

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int leader = 0; leader < 2; leader++)	// 1: the process is the leader of its process group, like a shell's job
    {
      pid_t pid = fork ();
      if (pid) { waitpid (pid, NULL, 0); continue; }
      setsid ();
      pid = fork ();			// like a daemon
      if (pid) { waitpid (pid, NULL, 0); _exit (0); }
      if (leader) setpgid (0, 0);
      signal (SIGHUP, handler); signal (SIGINT, handler);
      pid_t before = getsid (0);
      int m = posix_openpt (O_RDWR | O_NOCTTY);
      grantpt (m); unlockpt (m);
      int s = open (ptsname (m), O_RDWR);
      pid_t after = getsid (0);
      int tty = open ("/dev/tty", O_RDWR);
      write (m, "\003", 1);
      usleep (300000);
      if (tty >= 0) close (tty);
      close (s);
      close (m);
      usleep (300000);
      printf ("%s %s: getsid(0) was %d, is %d; open(\"/dev/tty\") %s; SIGINT from the terminal: %d, SIGHUP: %d; expected: same, fails, 0, 0\n",
	      before == after && tty < 0 && !hup && !intr ? "ok" : "BUG", leader ? "process group leader" : "other process",
	      before, after, tty < 0 ? "fails" : "succeeds", intr, hup);
      _exit (0);
    }
  return 0;
}
