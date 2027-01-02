/* A system() that fails must not run a cleanup handler of the program. */
#include "run.h"
#include <sys/resource.h>
static int cleaned;
static void cl (void *a) { cleaned++; }
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct rlimit rl = { 1, 1 };
  if (setrlimit (RLIMIT_NPROC, &rl)) printf ("setrlimit: %s\n", strerror (errno));
  pthread_cleanup_push (cl, NULL);
  errno = 0; int r = system ("true");
  printf ("%s system() failed (0x%x, %s) and ran the program's cleanup handler %d times (expected: 0)\n", cleaned ? "BUG" : "ok ", r, strerror (errno), cleaned);
  pthread_cleanup_pop (0);
  return 0;
}
