// What does a SIGCHLD handler get in si_status?
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

static volatile int code, status, count;
static void handler (int sig, siginfo_t *si, void *u)
{
  code = si->si_code; status = si->si_status; count++;
}

static void check (const char *what, int want_code, int want_status)
{
  for (int i = 0; i < 300 && !count; i++) usleep (10000);
  printf ("%s %s: si_code %d, si_status %d (%#x); expected si_code %d, si_status %d\n",
	  count && code == want_code && status == want_status ? "ok" : "BUG",
	  what, code, status, status, want_code, want_status);
  count = code = status = 0;
}

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct sigaction sa = { 0 };
  sa.sa_sigaction = handler; sa.sa_flags = SA_SIGINFO | SA_RESTART;
  sigaction (SIGCHLD, &sa, NULL);
  if (!fork ()) _exit (3);
  check ("_exit (3)", CLD_EXITED, 3);
  wait (NULL);
  pid_t pid = fork ();
  if (!pid) for (;;) pause ();
  usleep (200000);
  kill (pid, SIGSTOP);
  check ("SIGSTOP", CLD_STOPPED, SIGSTOP);
  kill (pid, SIGCONT);
  check ("SIGCONT", CLD_CONTINUED, SIGCONT);
  kill (pid, SIGKILL);
  check ("SIGKILL", CLD_KILLED, SIGKILL);
  wait (NULL);
  return 0;
}
