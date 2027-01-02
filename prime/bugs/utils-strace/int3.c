/* strace lets a program go on after a breakpoint exception, as if nothing had happened. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
static char *run (const char *cmd, char *buf)
{
  FILE *f = popen (cmd, "r");
  buf[fread (buf, 1, 99, f)] = 0;
  pclose (f);
  return buf;
}
int main (int argc, char **argv)
{
  char a[100], b[100];
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1)
    {
      write (1, "before ", 7);
      __asm__ volatile ("int3");
      write (1, "after", 5);
      return 0;
    }
  run ("./int3 x", a), run ("strace -o /tmp/o ./int3 x", b);
  printf ("%s: int3 in a program printed \"%s\" without strace, \"%s\" with strace\n", strcmp (a, b) ? "BUG" : "ok", a, b);
  return 0;
}
