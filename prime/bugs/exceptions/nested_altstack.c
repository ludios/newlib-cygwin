/* A signal that arrives while a handler runs on the alternate stack must not
   overwrite the frames of that handler. */
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static char stack[65536 * 4] __attribute__ ((aligned (16)));
static volatile char *sp1, *sp2;

static void h2 (int sig)
{
  volatile char a[4096];
  memset ((void *) a, 0x22, sizeof a);
  sp2 = a;
}

static volatile int damaged;
static void h1 (int sig)
{
  volatile char a[4096];
  memset ((void *) a, 0x11, sizeof a);
  sp1 = a;
  raise (SIGUSR2);
  for (int i = 0; i < (int) sizeof a; i++)
    if (a[i] != 0x11)
      damaged++;
  if (damaged)
    {
      static char buf[200];
      int n = snprintf (buf, sizeof buf,
	"BUG: the 2nd handler overwrote %d of 4096 bytes of the 1st one's stack; buffers at %p and %p\n",
	damaged, sp1, sp2);
      write (1, buf, n);
      _exit (1);
    }
}

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t pid = fork ();
  if (!pid)
    {
      stack_t ss = { .ss_sp = stack, .ss_size = sizeof stack };
      sigaltstack (&ss, NULL);
      struct sigaction sa = { .sa_flags = SA_ONSTACK };
      sa.sa_handler = h1;
      sigaction (SIGUSR1, &sa, NULL);
      sa.sa_handler = h2;
      sigaction (SIGUSR2, &sa, NULL);
      raise (SIGUSR1);
      printf ("ok: both handlers ran on separate parts of the alternate stack\n");
      _exit (0);
    }
  int st;
  waitpid (pid, &st, 0);
  if (WIFSIGNALED (st))
    printf ("BUG: child killed by signal %d\n", WTERMSIG (st));
  return 0;
}
