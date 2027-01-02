/* 3000 bytes are typed or pasted before a Windows program starts.  The terminal has no pseudo console, and its console has another code page. */
#include "term.h"
static int *status;
static void
prog (void)
{
  int st;
  struct termios t;
  tcgetattr (0, &t); cfmakeraw (&t); tcsetattr (0, TCSANOW, &t);	/* like bash */
  waitpid (cmd ("chcp 1252"), &st, 0);
  dprintf (1, "ready\n"); sleep (2);
  waitpid (cmd ("echo hello"), status, 0);
  dprintf (1, "\nTHE END\n"); sleep (1);
}
int main (void)
{
  char text[3000];
  status = mmap (NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  pid_t pid = start_term (false, prog);
  talk_ms (10000, "ready");
  write (m, memset (text, 'x', sizeof text), sizeof text);
  talk_ms (15000, "THE END");
  char *q = strstr (out, "fatal");
  result (q || *status, "`cmd /c echo hello` ends with status %#x, and the output has \"%.*s\" (expected: 0, and no error)", *status, q ? (int) strcspn (q, "\r\n") : 0, q ? q : "");
  kill (pid, SIGKILL);
}
