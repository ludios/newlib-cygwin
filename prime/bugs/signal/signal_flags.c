/* signal() must not keep SA_RESETHAND etc. of an earlier sigaction(), not even of the program that has exec()ed this one. */
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

static volatile int count;
static void handler (int sig) { count++; }

static void check (const char *what)
{
  int status;
  pid_t pid = fork ();
  if (pid == 0)
    {
      signal (SIGUSR1, handler);
      raise (SIGUSR1);
      raise (SIGUSR1);
      _exit (count);
    }
  waitpid (pid, &status, 0);
  if (WIFSIGNALED (status))
    printf ("BUG: %s: the second SIGUSR1 killed the process, expected 2 calls of the handler\n", what);
  else
    printf ("ok: %s: %d calls of the handler\n", what, WEXITSTATUS (status));
}

int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1)
    {
      check ("signal() in a new program after exec");
      return 0;
    }
  struct sigaction sa;
  memset (&sa, 0, sizeof sa);
  sa.sa_handler = handler;
  sa.sa_flags = SA_RESETHAND;
  sigaction (SIGUSR1, &sa, NULL);
  check ("signal() after sigaction() with SA_RESETHAND");
  execl ("/proc/self/exe", argv[0], "x", NULL);
  return 1;
}
