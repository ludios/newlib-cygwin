/* ru_maxrss of the children must be the largest one, not the sum */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/resource.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct rusage r, c; long max = 0;
  for (int i = 0; i < 10; i++)
    {
      pid_t p = fork ();
      if (!p) { char *m = malloc (20 << 20); memset (m, 1, 20 << 20); _exit (m[5] - 1); }
      wait4 (p, NULL, 0, &r);
      if (r.ru_maxrss > max) max = r.ru_maxrss;
    }
  getrusage (RUSAGE_CHILDREN, &c);
  printf ("%s: 10 children used up to %ld kB each, RUSAGE_CHILDREN says ru_maxrss %ld (expected %ld)\n", c.ru_maxrss > max ? "BUG" : "ok", max, c.ru_maxrss, max);
  return 0;
}
