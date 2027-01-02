/* End clients of cygserver with TerminateProcess(), as "kill -f" and the task manager
   do, in the middle of shmget().  With the option -d, which makes cygserver slower,
   this needs about 30 processes, without it about 700.
   Arguments: number of processes, and an option for cygserver. */
#include "server.h"

int
main (int argc, char **argv)
{
  int rounds = argc > 1 ? atoi (argv[1]) : 1500, status = -1, i, p[2];
  char c;
  start_server (argv[1] ? argv[2] : NULL, NULL);
  if (shmget (4711, 65536, IPC_CREAT | 0600) == -1)
    perror ("shmget");
  pipe (p);
  for (i = 0; i < rounds && waitpid (server, &status, WNOHANG) == 0; i++)
    {
      pid_t pid = fork ();
      if (!pid)
	{
	  shmget (4711, 0, 0);
	  write (p[1], "x", 1);
	  for (;;)
	    shmget (4711, 0, 0);
	}
      read (p[0], &c, 1);
      LARGE_INTEGER t, now, f;
      QueryPerformanceFrequency (&f);
      QueryPerformanceCounter (&t);
      t.QuadPart += rand () % 10000 * f.QuadPart / 1000000;
      do
	QueryPerformanceCounter (&now);
      while (now.QuadPart < t.QuadPart);
      HANDLE h = OpenProcess (PROCESS_TERMINATE, FALSE, cygwin_internal (CW_CYGWIN_PID_TO_WINPID, pid));
      TerminateProcess (h, 9);
      CloseHandle (h);
      waitpid (pid, NULL, 0);
      usleep (10000);
    }
  if (status != -1)
    {
      printf ("BUG: cygserver ended with exit status %d when process no. %d was killed in shmget(), expected: it goes on\n",
	      WEXITSTATUS (status), i);
      if (argc < 3)
	show_log ();
      else
	{
	  char cmd[100];
	  sprintf (cmd, "grep -a DuplicateHandle %s", server_log);
	  system (cmd);
	}
      server = 0;
    }
  else
    printf ("ok: cygserver still runs after %d processes were killed in shmget()\n", i);
  stop_server ();
}
