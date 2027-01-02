/* Closing the console window of bash must let it save its history, as
   kill -HUP does. */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <windows.h>
#include <sys/cygwin.h>
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1)
    {
      usleep (700000);
      if (argv[1][0] == 'k')
	kill (getppid (), 1);
      else
	PostMessageA (GetConsoleWindow (), WM_CLOSE, 0, 0);
      return 0;
    }
  for (int k = 1; k >= 0; k--) {
  FILE *f = fopen ("rc", "w");
  fprintf (f, "HISTFILE=/test/hist\nHISTSIZE=500\nset -o history\nfor i in {1..300}; do history -s \"echo command $i\"; done\n: > /test/started\n/test/closebash %s &\n", k ? "k" : "c");
  fclose (f);
  int saved = 0;
  for (int i = 0; i < 4; i++)
    {
      STARTUPINFOA start = { .cb = sizeof start, .dwFlags = STARTF_USESHOWWINDOW, .wShowWindow = SW_HIDE };
      PROCESS_INFORMATION pi;
      unlink ("hist"); unlink ("started");
      char cmd[400];
      cygwin_conv_path (CCP_POSIX_TO_WIN_A, "/bin/bash.exe", cmd, 300);
      strcat (cmd, " --noprofile --rcfile /test/rc -i");
      if (!CreateProcessA (NULL, cmd, NULL, NULL, FALSE, CREATE_NEW_CONSOLE, NULL, NULL, &start, &pi))
	return 1;
      if (WaitForSingleObject (pi.hProcess, 6000) == WAIT_TIMEOUT)
	TerminateProcess (pi.hProcess, 1), printf ("timeout\n");
      DWORD st; GetExitCodeProcess (pi.hProcess, &st);
      int ok = access ("hist", F_OK) == 0;
      saved += ok;
    }
  printf ("%s: %s: bash saved its history in %d of 4 cases\n", saved == 4 ? "ok" : "BUG", k ? "kill -HUP" : "closing the console window", saved);
  }
  return 0;
}
