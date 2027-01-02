/* exec() while other threads call system() must not hang. Runs on Linux, too. */
#include "execcommon.h"
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  AGAIN
  int bad = 0, n, st;
  for (n = 0; n < 50 && !bad; n++)
    {
      pid_t p = start (4, n, "0"); double a = now ();
      while (waitpid (p, &st, WNOHANG) == 0 && !bad)
	if (now () - a > 15) bad++; else usleep (10000);
    }
  printf ("%s execl() while 4 threads call system(): %s\n", bad ? "BUG" : "ok ", bad ? "has hung for 15 s (expected: runs at once)" : "never hung");
  return 0;
}
