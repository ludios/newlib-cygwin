/* A Windows program in a terminal whose size is 0x0, e.g. one from `ssh -tt` without a terminal */
#include "term.h"
static void prog (void) { int st; usleep (500000); waitpid (cmd ("echo one"), &st, 0); dprintf (1, "THE END\n"); sleep (1); }
int main (void)
{
  struct winsize none = { 0 };
  pid_t p = start_term (true, prog);
  ioctl (m, TIOCSWINSZ, &none);
  talk_ms (15000, "THE END");
  char *q = strstr (out, "CreatePseudoConsole");
  result (q, "the output has the line \"%.*s\" (expected: nothing like that)", q ? (int) strcspn (q, "\r\n") : 0, q ? q : "");
  kill (p, SIGKILL);
}
