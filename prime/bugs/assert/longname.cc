/* A failed assertion in a function whose type parameters make its name longer
   than 16 kB, as happens with expression templates and the like.  */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <assert.h>
#include <sys/wait.h>
template<class A, class B> struct pair { };
template<class A> using twice = pair<A, A>;
template<class A> using times16 = twice<twice<twice<twice<A>>>>;
static size_t length;
template<class T> void f (T)
{
  int n = 0;
  length = strlen (__PRETTY_FUNCTION__);
  if (!length) return;
  assert (n > 0);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int p[2], st = 0, n = 0, r;
  char buf[4096];
  pipe (p);
  pid_t pid = fork ();
  if (!pid)
    {
      dup2 (p[1], 2); close (p[0]); close (p[1]);
      f (times16<times16<twice<twice<twice<int>>>>> ());
    }
  close (p[1]);
  while ((r = read (p[0], buf, sizeof buf)) > 0) n += r;
  waitpid (pid, &st, 0);
  bool ok = WIFSIGNALED (st) && WTERMSIG (st) == SIGABRT && n > 16384;
  printf ("%s: a failed assertion ended the program with status %#x and wrote %d bytes, expected SIGABRT (%#x) and more than 16384 bytes\n", ok ? "ok" : "BUG", st, n, SIGABRT);
}
