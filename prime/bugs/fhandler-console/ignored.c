/* Ctrl+C makes read() fail with EINTR, though SIGINT is ignored or blocked */
#define SECONDS 25
#include "con.h"
static void handler (int s) { }
static void
check (const char *name, bool block)
{
  struct sigaction a = { .sa_handler = block ? handler : SIG_IGN };
  sigset_t set;
  char b[100];
  int status;
  sigemptyset (&set);
  sigaddset (&set, SIGINT);
  pid_t pid = fork ();
  if (!pid)
    {
      sigaction (SIGINT, &a, NULL);
      if (block)
	sigprocmask (SIG_BLOCK, &set, NULL);
      errno = 0;
      int n = read (0, b, 100), e = errno;
      report ("%s: SIGINT %s, Ctrl+C: read () = %d, %s (expected: 3)\n",
	      n == 3 ? "ok" : "BUG", name, n, n < 0 ? strerror (e) : "no error");
      _exit (0);
    }
  usleep (500000);
  type ("\003");
  usleep (500000);
  type ("ok\r");
  waitpid (pid, &status, 0);
  tcflush (0, TCIFLUSH);
}
static void
test (void)
{
  int status;
  signal (SIGINT, SIG_IGN);
  check ("ignored", false);
  check ("blocked", true);
  pid_t pid = fork ();
  if (!pid)
    {
      signal (SIGINT, SIG_DFL);
      dup2 (report_fd, 2);
      dup2 (report_fd, 1);
      execlp ("bash", "bash", "-c", "trap '' INT; exec sed -n 's/^/got /p'",
	      NULL);
      _exit (1);
    }
  usleep (3000000);
  type ("\003");
  usleep (500000);
  type ("ok\r\004");
  waitpid (pid, &status, 0);
  report ("%s: trap '' INT; sed, Ctrl+C: sed ends with status %d (expected: 0)\n",
	  status ? "BUG" : "ok", WEXITSTATUS (status));
}
