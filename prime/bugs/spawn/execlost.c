/* waitpid() must wait for a program that was started with exec() while other
   threads called system(). Runs on Linux, too. */
#include "execcommon.h"
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  AGAIN
  int bad = 0, n, st;
  for (n = 0; n < 60 && !bad; n++)
    {
      pid_t p = start (3, n, "1500"); double a = now ();
      alarm (100);
      waitpid (p, &st, 0);
      double d = now () - a;
      if (st == 0) { bad++; printf ("BUG waitpid() returned after %.1f s with status 0, but the program runs for 1.5 s and returns 7 (round %d)\n", d, n); }
    }
  if (!bad) printf ("ok  %d rounds\n", n);
  return 0;
}
