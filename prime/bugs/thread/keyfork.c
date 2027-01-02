/* fork() while another thread runs a key's destructor, then
   pthread_key_delete() in the child */
#include <stdio.h>
#include <pthread.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

static pthread_key_t key;
static volatile int in_dtor;
static void dtor (void *p) { in_dtor = 1; sleep (2); }
static void *fn (void *arg) { pthread_setspecific (key, (void *) 1); return NULL; }

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pthread_key_create (&key, dtor);
  pthread_t t;
  pthread_create (&t, NULL, fn, NULL);
  while (!in_dtor)
    usleep (10000);
  int status = 0;
  pid_t pid = fork ();
  if (!pid)
    {
      pthread_key_delete (key);
      _exit (0);
    }
  pid_t r = 0;
  for (int i = 0; i < 50 && !r; i++)
    {
      usleep (100000);
      r = waitpid (pid, &status, WNOHANG);
    }
  printf ("%s: pthread_key_delete() in the child %s\n", r ? "ok" : "BUG", r ? "returned" : "hangs");
  if (!r)
    kill (pid, SIGKILL);
  return 0;
}
