/* An argument of a batch file must not be run as a command. */
#include "run.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  file ("/tmp/show.bat", "@exit 0\r\n", 0755); unlink ("/tmp/created");
  pid_t p = fork ();
  if (!p)
    {
      char *av[] = { "/tmp/show.bat", "a&echo>created", NULL };
      chdir ("/tmp"); execv ("/tmp/show.bat", av); _exit (1);
    }
  waitpid (p, 0, 0);
  int first = access ("/tmp/created", F_OK) == 0;
  file ("/tmp/show.bat", "@echo {%1}>out.txt\r\n", 0755); unlink ("/tmp/created");
  p = fork ();
  if (!p)
    {
      char *av[] = { "/tmp/show.bat", "a&echo>created", NULL };
      chdir ("/tmp"); execv ("/tmp/show.bat", av); _exit (1);
    }
  waitpid (p, 0, 0);
  int second = access ("/tmp/created", F_OK) == 0;
  char b[100] = ""; FILE *f = fopen ("/tmp/out.txt", "r"); if (f) { fgets (b, 100, f); b[strcspn (b, "\r\n")] = 0; }
  printf ("%s the argument \"a&echo>created\" of a batch file %s created, and the batch file got %s (expected: not created, {\"a&echo>created\"})\n", first || second ? "BUG" : "ok ", first || second ? "was run as a command: file" : "was not run: no file", b);
  return 0;
}
