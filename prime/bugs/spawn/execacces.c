/* execvp() must fail with EACCES if it found something that it may not run. Runs on Linux, too. */
#include "run.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  mkdir ("/tmp/acc", 0755); mkdir ("/tmp/acc/adir", 0755);
  file ("/tmp/acc/noexec", "#!/bin/sh\n", 0644);
  setenv ("PATH", "/tmp/acc:/usr/bin:/bin", 1);
  t ("execvp() of a file in PATH without x permission", execvp, "noexec", EACCES);
  t ("execvp() of a directory", execvp, "/tmp/acc/adir", EACCES);
  t ("execv() of a directory", execv, "/tmp/acc/adir", EACCES);
  return 0;
}
