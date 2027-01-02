/* After setenv ("LD_PRELOAD"), fork() loads that DLL into the child, as if the
   program were linked with it: its constructors don't run, and fork() in the
   child always fails. With a shell, which the second test shows, this hits any
   script that exports LD_PRELOAD and has nested subshells. */
#include "dlltest.h"

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  setenv ("LD_PRELOAD", "/bin/cygz.dll", 1);
  pid_t pid = fork ();
  if (pid == 0)
    {
      pid_t child = fork ();
      int e = errno;
      if (child == 0) _exit (0);
      _exit (child < 0 ? e : 0);
    }
  int status;
  waitpid (pid, &status, 0);
  printf ("%s: fork() in a child after setenv (\"LD_PRELOAD\"): %s, expected success\n", status ? "BUG" : "ok", status ? strerror (WEXITSTATUS (status)) : "success");
  unsetenv ("LD_PRELOAD");

  pid = fork ();
  if (pid == 0)
    {
      execl ("/bin/timeout", "timeout", "3", "/bin/bash", "-c", "export LD_PRELOAD=/bin/cygz.dll; x=$(echo $(echo nested)); [[ $x == nested ]]", NULL);
      _exit (1);
    }
  waitpid (pid, &status, 0);
  printf ("%s: bash: export LD_PRELOAD=/bin/cygz.dll; x=$(echo $(echo nested)): exit status %d%s, expected 0\n", status ? "BUG" : "ok", WEXITSTATUS (status), WEXITSTATUS (status) == 124 ? " (still retrying fork() after 3 s)" : "");
}
