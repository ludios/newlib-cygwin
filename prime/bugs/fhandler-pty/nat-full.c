/* A terminal without a pseudo console writes to its master with O_NONBLOCK while a Windows program runs that doesn't read */
#include "term.h"
static void
prog (void)
{
  int st; struct termios t;
  tcgetattr (0, &t); t.c_lflag &= ~ECHO; tcsetattr (0, TCSANOW, &t);
  waitpid (cmd ("echo ready& ping -n 15 127.0.0.1 > nul"), &st, 0);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int *total = mmap (NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  pid_t t = fork ();
  if (t == 0)
    {
      pid_t pid = start_term (false, prog);
      talk_ms (10000, "ready"); usleep (500000);
      fcntl (m, F_SETFL, O_RDWR | O_NONBLOCK);
      char line[1000]; memset (line, 'x', 999); line[999] = '\n';
      for (int n; *total < 300000 && (n = write (m, line, 1000)) > 0; *total += n);
      kill (pid, SIGKILL);
      _exit (0);
    }
  int st = wait_ms (t, 8000);
  result (st == -1, "write() with O_NONBLOCK %s after %d bytes (expected: returns, e.g. with EAGAIN)", st == -1 ? "hangs" : "returns", *total);
  _exit (0);
}
