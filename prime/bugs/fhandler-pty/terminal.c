/* run a bash script in a terminal with a pseudo console:  ./terminal PCON 'script' */
#include "term.h"
static char **args;
static void prog (void) { setenv ("PATH", "/bin:/c/Windows/System32:/cygdrive/c/Windows/System32", 1); execlp ("bash", "bash", "-c", args[2], NULL); }
int main (int argc, char **argv)
{
  args = argv;
  pid_t p = start_term (atoi (argv[1]), prog);
  talk_ms (argc > 3 ? atoi (argv[3]) : 15000, "THE END");
  show ("terminal");
  kill (p, SIGKILL);
}
