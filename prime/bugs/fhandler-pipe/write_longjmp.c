#include <errno.h>
#include <fcntl.h>
#include <setjmp.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
/* A signal handler leaves write() with siglongjmp().  Then somebody reads from
   the pipe.  Check whether that changes unused memory of the stack. */
static sigjmp_buf env;
static void jump (int s) { siglongjmp (env, 1); }
static int p[2];
static char big[65536];
static int __attribute__ ((noinline)) check (void)
{
  volatile unsigned char a[16384]; int bad = 0;
  memset ((void *) a, 0xaa, sizeof a);
  /* Empty the pipe. */
  fcntl (p[0], F_SETFL, O_NONBLOCK);
  int total = 0, n;
  while ((n = read (p[0], big, sizeof big)) > 0) total += n;
  for (int i = 0; i < sizeof a; i += 8)
    if (*(uint64_t *) (a + i) != 0xaaaaaaaaaaaaaaaaull) { bad++; printf ("a[%d] = 0x%llx\n", i, (long long) *(uint64_t *) (a + i)); }
  printf ("read %d bytes\n", total);
  return bad;
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pipe (p);
  fcntl (p[1], F_SETFL, O_NONBLOCK);
  while (write (p[1], big, 4096) > 0);
  fcntl (p[1], F_SETFL, 0);
  signal (SIGALRM, jump);
  if (!sigsetjmp (env, 1)) { alarm (1); write (p[1], big, 4096); }
  int bad = check ();
  printf ("%s %d words of an array on the stack changed by themselves; expected 0\n", bad ? "BUG" : "ok", bad);
}
