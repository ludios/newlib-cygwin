/* A terminal writes 60000 bytes at once, e.g. a paste, while a Windows program with a pseudo console waits for input */
#include "term.h"
static void prog (void) { int st; waitpid (cmd ("set /p x=ready"), &st, 0); }
static void *
terminal (void *arg)
{
  char path[PATH_MAX];
  size_t size = (size_t) arg;
  write (m, memset (malloc (size), 'z', size), size);
  realpath ("/usr/lib/../bin/./sh", path);
  return NULL;
}
static int
run (size_t size)
{
  pid_t t = fork ();
  if (t == 0)
    {
      pthread_t thread;
      pid_t pid = start_term (true, prog);
      talk_ms (10000, "ready");
      pthread_create (&thread, NULL, terminal, (void *) size); pthread_join (thread, NULL);
      kill (pid, SIGKILL);
      _exit (42);
    }
  return wait_ms (t, 15000);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int small = run (32768), large = run (60000);
  result (large != 42 << 8, "the terminal's exit status is %#x after a write() of 32768 bytes, and %#x after one of 60000 bytes (expected: 0x2a00 for both)", small, large);
  _exit (0);
}
