/* A program that is started with exec() while another thread calls system()
   must not crash. Runs on Linux, too. */
#include "execforkcommon.h"
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  AGAIN
  int bad = 0, n, st;
  for (n = 0; n < 40; n++)
    {
      waitpid (start (1, n, "0"), &st, 0);
      if (WIFEXITED (st) && WEXITSTATUS (st) == 127) bad++;
    }
  printf ("%s %d of %d programs started by execl() while another thread called fork() died while starting, with status 127 (expected: none)\n", bad ? "BUG" : "ok ", bad, n);
  return 0;
}
