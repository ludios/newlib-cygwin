/* Timers of timer_create() must be gone after exec, also if the program was
   started by a Windows program, here cmd.exe.  */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/cygwin.h>
#include <time.h>
#include <unistd.h>

static void on_signal (int sig, siginfo_t *si, void *uc) { }

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct sigaction sa = {.sa_sigaction = on_signal, .sa_flags = SA_SIGINFO};
  if (argc == 1)
    for (int handler = 0; handler < 2; handler++)
      {
	char win[500], cmd[1000], line[500];
	cygwin_conv_path (CCP_POSIX_TO_WIN_A, argv[0], win, sizeof win);
	snprintf (cmd, sizeof cmd, "/cygdrive/c/Windows/System32/cmd.exe /v:on /c '%s %s & echo status !ERRORLEVEL!'",
		  win, handler ? "old handler" : "old default");
	FILE *f = popen (cmd, "r");
	int ok = 0, status = -1;
	while (fgets (line, sizeof line, f))
	  {
	    ok |= !strncmp (line, "finished", 8);
	    sscanf (line, "status %d", &status);
	  }
	printf ("%s: new program %s a handler: %s, exit status 0x%x, expected 0\n",
		ok ? "ok" : "BUG", handler ? "with" : "without",
		ok ? "finished" : "killed by the old program's timer", status);
      }
  else if (!strcmp (argv[1], "old"))
    {
      timer_t t;
      struct sigevent ev = {.sigev_notify = SIGEV_SIGNAL, .sigev_signo = SIGUSR1};
      timer_create (CLOCK_MONOTONIC, &ev, &t);
      struct itimerspec it = {{0, 0}, {2, 0}};
      timer_settime (t, 0, &it, NULL);
      execl (argv[0], argv[0], "new", argv[2], NULL);
    }
  else
    {
      if (argv[2][0] == 'h')
	sigaction (SIGUSR1, &sa, NULL);
      time_t end = time (NULL) + 4;
      while (time (NULL) < end)
	usleep (100000);
      puts ("finished");
    }
  return 0;
}
