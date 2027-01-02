/* A Windows program writes 20000 times an e with an acute accent at once, in code page 1252.  The terminal has no pseudo console. */
#include "term.h"
static void prog (void) { int st; setenv ("LANG", "en_US.UTF-8", 1); waitpid (cmd ("chcp 1252 > nul& type accents.txt"), &st, 0); sleep (1); dprintf (1, "THE END\n"); sleep (1); }
int main (void)
{
  enum { COUNT = 20000 };
  FILE *f = fopen ("accents.txt", "w");
  for (int i = 0; i < COUNT; i++) putc (0xe9, f);
  fclose (f);
  pid_t p = start_term (false, prog);
  talk_ms (15000, "THE END");
  int n = 0;
  for (size_t i = 0; i + 1 < got; i++) n += !memcmp (out + i, "\xc3\xa9", 2);
  result (n != COUNT, "%d of %d characters of `type accents.txt` arrive (expected: all)", n, COUNT);
  kill (p, SIGKILL);
}
