/* Two threads run a Windows program each, in a terminal with a pseudo console */
#include "term.h"
#include <process.h>
static int *status;
static void *first (void *arg) { status[0] = spawnlp (_P_WAIT, "cmd", "cmd", "/c", "ping -n 5 127.0.0.1 > nul& echo one", NULL); return NULL; }
static void *second (void *arg) { status[1] = spawnlp (_P_WAIT, "cmd", "cmd", "/c", "echo two", NULL); return NULL; }
static void
prog (void)
{
  pthread_t a, b;
  pthread_create (&a, NULL, first, NULL); sleep (1);
  pthread_create (&b, NULL, second, NULL);
  pthread_join (b, NULL); pthread_join (a, NULL);
  dprintf (1, "THE END\n"); sleep (1);
}
int main (void)
{
  status = mmap (NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  pid_t p = start_term (true, prog);
  talk_ms (15000, "THE END");
  bool one = strstr (out, "one"), two = strstr (out, "two");
  result (!one || !two, "the 1st program's output %s, its status is %#x; the 2nd program's output %s (expected: both arrive, status 0)", one ? "arrives" : "is lost", status[0], two ? "arrives" : "is lost");
  kill (p, SIGKILL);
}
