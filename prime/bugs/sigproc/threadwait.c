/* Each thread that has called waitpid() leaks a handle */
#include <stdio.h>
#include <signal.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/wait.h>
#include <windows.h>
static int dowait;
static void *t (void *a)
{
  if (dowait) waitpid (-1, NULL, WNOHANG);
  return NULL;
}
static DWORD run (void)
{
  DWORD a, b;
  pthread_t p;
  for (int i = 0; i < 20; i++) { pthread_create (&p, NULL, t, NULL); pthread_join (p, NULL); }
  Sleep (300);
  GetProcessHandleCount (GetCurrentProcess (), &a);
  for (int i = 0; i < 500; i++) { pthread_create (&p, NULL, t, NULL); pthread_join (p, NULL); }
  Sleep (300);
  GetProcessHandleCount (GetCurrentProcess (), &b);
  return b - a;
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int n0 = run ();
  dowait = 1;
  int n = run ();
  printf ("%s: 500 threads which call waitpid() leave %d more handles behind (expected about 0; without waitpid(): %d)\n", n > n0 + 250 ? "BUG" : "ok", n, n0);
  return 0;
}
