/* Errors of path names in execv() and execvp(). Runs on Linux, too. */
#include "run.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char lng[1000]; memset (lng, 'a', 999); memcpy (lng, "/tmp/", 5); lng[999] = 0;
  file ("/tmp/afile", "", 0644); unlink ("/tmp/selfloop"); symlink ("selfloop", "/tmp/selfloop");
  t ("execvp() of a symlink to itself", execvp, "/tmp/selfloop", ELOOP);
  t ("execv() of a symlink to itself", execv, "/tmp/selfloop", ELOOP);
  t ("execv (\"/bin/sh/\")", execv, "/bin/sh/", ENOTDIR);
  t ("execv (\"/tmp/afile/x\")", execv, "/tmp/afile/x", ENOTDIR);
  t ("execv() of a name with 994 characters", execv, lng, ENAMETOOLONG);
  return 0;
}
