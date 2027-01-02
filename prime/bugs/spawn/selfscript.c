/* A script that is its own interpreter. Runs on Linux, too. */
#include "run.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  file ("/tmp/selfscript", "#!/tmp/selfscript\n", 0755);
  t ("execv() of a script that is its own interpreter", execv, "/tmp/selfscript", ELOOP);
  return 0;
}
