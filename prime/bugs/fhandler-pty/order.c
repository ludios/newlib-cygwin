/* 66000 bytes are typed or pasted while a Windows program runs that doesn't read, in a terminal without a pseudo console */
#include "term.h"
enum { COUNT = 6000, LINE = 11 };
static char *all;
static void
prog (void)
{
  int st, n;
  struct termios t;
  tcgetattr (0, &t); cfmakeraw (&t); tcsetattr (0, TCSANOW, &t);
  waitpid (cmd ("echo ready& ping -n 6 127.0.0.1 > nul"), &st, 0);
  for (int got = 0; got < COUNT * LINE && (n = timed_read (0, all + got, 4096, 2000)) > 0; got += n);
  dprintf (1, "\nTHE END\n"); sleep (1);
}
int main (void)
{
  all = mmap (NULL, COUNT * LINE + 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  pid_t pid = start_term (false, prog);
  talk_ms (10000, "ready"); usleep (500000);
  char *text = malloc (COUNT * LINE + 100);
  for (int i = 0; i < COUNT; i++) sprintf (text + i * LINE, "line %05d\n", i);
  for (int i = 0; i < COUNT * LINE; i += 1000) write (m, text + i, 1000);
  talk_ms (20000, "THE END");
  char *first = strstr (all, "line ");
  result (memcmp (all, text, COUNT * LINE), "%zu of %d bytes arrive, and the first line in them is \"%.10s\" (expected: \"line 00000\")", strlen (all), COUNT * LINE, first ? first : "");
  kill (pid, SIGKILL);
}
