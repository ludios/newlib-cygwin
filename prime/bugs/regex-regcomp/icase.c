/* REG_ICASE and a letter whose other case is ASCII, such as the Turkish dotless
   i: regcomp() and regfree() free memory twice, and the process crashes.  */
#include "re.h"
#include <sys/wait.h>
int main (void)
{
  START;
  static const char *words[] = { "ısı", "ışık", "kapı açık", "ırmak|kapı|ışık" };
  for (int i = 0; i < 4; i++)
    {
      int status;
      pid_t pid = fork ();
      if (pid == 0)
	{
	  regex_t r[20];
	  setlocale (LC_ALL, U);
	  for (int n = 0; n < 20; n++) if (regcomp (&r[n], words[i], E | I)) _exit (1);
	  for (int n = 0; n < 20; n++) regfree (&r[n]);
	  _exit (0);
	}
      waitpid (pid, &status, 0);
      if (WIFSIGNALED (status)) printf ("BUG regcomp (\"%s\", REG_ICASE) and regfree, 20 times: killed by signal %d, expected exit status 0\n", words[i], WTERMSIG (status));
      else printf ("%s regcomp (\"%s\", REG_ICASE) and regfree, 20 times: exit status %d, expected 0\n", status ? "BUG" : "ok ", words[i], WEXITSTATUS (status));
    }
}
