/* A Windows program that is started without a controlling terminal, like with Python's subprocess.run (..., start_new_session=True) */
#include "term.h"
static int *error;
static void
prog (void)
{
  int st;
  waitpid (cmd ("echo one"), &st, 0);
  pid_t p = fork ();
  if (p == 0)
    {
      setsid ();
      execl (getenv ("COMSPEC"), "cmd.exe", "/c", "echo two", NULL);
      *error = errno;
      _exit (1);
    }
  waitpid (p, &st, 0);
  dprintf (1, "\nTHE END\n"); sleep (1);
}
int main (void)
{
  error = mmap (NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  pid_t p = start_term (true, prog);
  talk_ms (15000, "THE END");
  result (*error, "exec() of cmd.exe after setsid(): %s (expected: no error)", *error ? strerror (*error) : "no error");
  kill (p, SIGKILL);
}
