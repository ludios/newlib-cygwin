/* exec() keeps siginterrupt() and SA_RESETHAND, SA_NODEFER ... */
#include <stdio.h>
#include <signal.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <sys/wait.h>
static volatile int n;
static void h (int s) { n++; }
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct sigaction sa = { .sa_handler = SIG_IGN, .sa_flags = SA_RESETHAND | SA_NODEFER | SA_NOCLDSTOP };
  if (argc == 1)
    {
      siginterrupt (SIGALRM, 1);
      sigaction (SIGUSR1, &sa, NULL);
      sa.sa_handler = SIG_DFL;
      sigaction (SIGUSR2, &sa, NULL);
      sigaction (SIGCHLD, &sa, NULL);
      execl ("/proc/self/exe", "x", "y", NULL);
      return 1;
    }
  struct sigaction o;
  sigaction (SIGUSR1, NULL, &o);
  printf ("  SIGUSR1: handler %p flags %x\n", o.sa_handler, o.sa_flags);
  sigaction (SIGUSR2, NULL, &o);
  printf ("%s: after exec(), sa_flags of SIGUSR2 are %x (expected 0)\n", o.sa_flags & ~0x4000000 ? "BUG" : "ok", o.sa_flags & ~0x4000000);
  signal (SIGUSR2, h);
  raise (SIGUSR2);
  sigaction (SIGUSR2, NULL, &o);
  printf ("%s: after exec(), signal (SIGUSR2, h), raise (SIGUSR2), the handler is %s (expected: h)\n", o.sa_handler == h ? "ok" : "BUG", o.sa_handler == h ? "h" : "not h");

  int p[2];
  pipe (p);
  char c;
  signal (SIGALRM, h);
  alarm (1);
  if (!fork ()) { sleep (2); write (p[1], "x", 1); _exit (0); }
  errno = 0;
  int r = read (p[0], &c, 1);
  printf ("%s: after exec(), signal (SIGALRM, h), a read() that SIGALRM interrupts returns %d, %s (expected 1, as signal() sets SA_RESTART)\n", r == 1 ? "ok" : "BUG", r, strerror (errno));

  n = 0;
  signal (SIGCHLD, h);
  pid_t pid = fork ();
  if (!pid) for (;;) sleep (1);
  usleep (300000);
  while (waitpid (-1, NULL, WNOHANG) > 0) ;
  usleep (100000);
  n = 0;
  kill (pid, SIGSTOP);
  usleep (500000);
  printf ("%s: after exec(), signal (SIGCHLD, h), a child stopped: %d SIGCHLD (expected 1)\n", n ? "ok" : "BUG", n);
  kill (pid, SIGKILL);
  return 0;
}
