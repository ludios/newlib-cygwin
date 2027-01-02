#include <errno.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
/* A signal handler leaves read() with siglongjmp().  Then a child reads. */
static sigjmp_buf env;
static void jump (int s) { siglongjmp (env, 1); }
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int p[2], st; char c; pipe (p);
  signal (SIGALRM, jump);
  if (!sigsetjmp (env, 1)) { alarm (1); read (p[0], &c, 1); }
  signal (SIGALRM, SIG_DFL);
  write (p[1], "abc", 3);
  pid_t pid = fork ();
  if (!pid) { alarm (5); ssize_t n = read (p[0], &c, 1); _exit (n == 1 ? 0 : 1); }
  waitpid (pid, &st, 0);
  printf ("%s the child's read() %s; expected: returns 1 at once\n", st ? "BUG" : "ok", WIFSIGNALED (st) ? "didn't return within 5 s" : st ? "failed" : "returned 1");
}
