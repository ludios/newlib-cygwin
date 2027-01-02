/* What a shell does for Ctrl+Z and fg with a Windows program, 50 times */
#include "term.h"
static DWORD *count;
static void
prog (void)
{
  signal (SIGTTOU, SIG_IGN);
  pid_t p = fork ();
  if (p == 0) { setpgid (0, 0); tcsetpgrp (0, getpid ()); execl (getenv ("COMSPEC"), "cmd.exe", "/c", "ping -n 15 127.0.0.1 > nul", NULL); _exit (1); }
  setpgid (p, p); sleep (3);
  for (int i = -2; i < 50; i++)
    {
      if (i == 0) GetProcessHandleCount (GetCurrentProcess (), &count[0]);
      tcsetpgrp (0, getpgrp ()); tcsetpgrp (0, p);
    }
  GetProcessHandleCount (GetCurrentProcess (), &count[1]);
  kill (-p, SIGKILL);
  dprintf (1, "THE END\n"); sleep (1);
}
int main (void)
{
  count = mmap (NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  pid_t p = start_term (true, prog);
  talk_ms (20000, "THE END");
  result (count[1] > count[0] + 10, "the shell has %lu handles, and %lu after 50 times tcsetpgrp() to itself and back (expected: the same)", count[0], count[1]);
  kill (p, SIGKILL);
}
