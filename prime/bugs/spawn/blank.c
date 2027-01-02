/* execvp() must give a script whose first line is "#! " to /bin/sh. Runs on Linux, too. */
#include "run.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  file ("/tmp/blank1", "#!\nexit 42\n", 0755); file ("/tmp/blank2", "#! \nexit 42\n", 0755);
  t ("execvp() of a script that begins with \"#!\"", execvp, "/tmp/blank1", 0);
  t ("execvp() of a script that begins with \"#! \"", execvp, "/tmp/blank2", 0);
  return 0;
}
