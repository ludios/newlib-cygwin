/* When its console window gets closed, a program gets SIGHUP. Its handler must
   have time to save data. */
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <windows.h>

static int log_fd;
static void hup (int s)
{
  write (log_fd, "B", 1);
  usleep (300000);		/* Saving takes 0.3 s */
  write (log_fd, "E", 1);
  _exit (0);
}

int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1)
    {
      log_fd = open ("close_event.log", O_WRONLY | O_CREAT | O_TRUNC, 0600);
      signal (SIGHUP, hup);
      write (log_fd, "S", 1);
      PostMessageA (GetConsoleWindow (), WM_CLOSE, 0, 0);
      if (argv[1][0] == 'c')
	for (;;)
	  ;
      for (;;)
	pause ();
    }
  for (int i = 0; i < 2; i++)
    {
      STARTUPINFOA start = { .cb = sizeof start, .dwFlags = STARTF_USESHOWWINDOW, .wShowWindow = SW_HIDE };
      PROCESS_INFORMATION pi;
      char program[MAX_PATH], cmd[MAX_PATH + 10], text[10] = "";
      DWORD status;
      unlink ("close_event.log");
      GetModuleFileNameA (NULL, program, sizeof program);
      sprintf (cmd, "\"%s\" %s", program, i ? "compute" : "pause");
      if (!CreateProcessA (program, cmd, NULL, NULL, FALSE, CREATE_NEW_CONSOLE, NULL, NULL, &start, &pi))
	return 1;
      DWORD t = GetTickCount ();
      if (WaitForSingleObject (pi.hProcess, 12000) == WAIT_TIMEOUT)
	TerminateProcess (pi.hProcess, 1);
      t = GetTickCount () - t;
      GetExitCodeProcess (pi.hProcess, &status);
      int f = open ("close_event.log", O_RDONLY);
      read (f, text, sizeof text - 1);
      printf ("%s: %s: after %u ms, exit status %#x, the handler of SIGHUP %s (%s)\n",
	      !strcmp (text, "SBE") ? "ok" : "BUG", i ? "computing" : "in pause()", (unsigned) t, (unsigned) status,
	      !strcmp (text, "S") ? "didn't start" : !strcmp (text, "SB") ? "was killed in the middle" : !strcmp (text, "SBE") ? "finished" : "?", text);
    }
  return 0;
}
