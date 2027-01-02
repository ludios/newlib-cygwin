/* The number of a descriptor is lost if a signal handler leaves a waiting open() with siglongjmp(), or if the thread is cancelled. */
#include <stdio.h>
#include <setjmp.h>
#include <signal.h>
#include <unistd.h>
#include <fcntl.h>
#include <pthread.h>
#include <sys/stat.h>
static sigjmp_buf jb;
static void handler (int sig) { siglongjmp (jb, 1); }
static void *thread (void *arg) { open ("oj.fifo", O_RDONLY); return NULL; }
static int lowest (void) { int fd = dup (0); close (fd); return fd; }
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  mkfifo ("oj.fifo", 0600);
  signal (SIGALRM, handler);
  int a = lowest ();
  for (volatile int i = 0; i < 2; i++)
    if (!sigsetjmp (jb, 1)) { alarm (1); open ("oj.fifo", O_RDONLY); }
  int b = lowest ();
  printf ("%s: after leaving open (FIFO) twice with siglongjmp(), the lowest free descriptor is %d, expected %d\n", a == b ? "ok" : "BUG", b, a);
  pthread_t t; pthread_create (&t, NULL, thread, NULL); sleep (1); pthread_cancel (t); pthread_join (t, NULL);
  int c = lowest ();
  printf ("%s: after cancelling a thread in open (FIFO), the lowest free descriptor is %d, expected %d\n", b == c ? "ok" : "BUG", c, b);
  unlink ("oj.fifo");
  return 0;
}
