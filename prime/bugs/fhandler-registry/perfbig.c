/* Reading HKEY_PERFORMANCE_DATA aborts the program when Windows runs many threads. */
#include "reg.h"
static DWORD WINAPI thr (LPVOID a) { Sleep (INFINITE); return 0; }
static int total (const char *name)
{
  char p[200]; snprintf (p, sizeof p, "/proc/registry/HKEY_PERFORMANCE_DATA/%s", name);
  int fd[2]; pipe (fd);
  pid_t pid = fork ();
  if (!pid)
    {
      int f = open (p, O_RDONLY); static char b[65536]; ssize_t n; int sum = 0;
      while ((n = read (f, b, sizeof b)) > 0) sum += n;
      write (fd[1], &sum, sizeof sum); _exit (0);
    }
  close (fd[1]); int sum = -1; read (fd[0], &sum, sizeof sum); close (fd[0]);
  int st; waitpid (pid, &st, 0);
  if (st) printf ("BUG: reading %s: the program ended with status 0x%x\n", name, st); else printf ("ok: %s has %d bytes\n", name, sum);
  return sum;
}
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  total ("Global"); total ("Costly");
  int n = argc > 1 ? atoi (argv[1]) : 0, ok = 0;
  for (int i = 0; i < n; i++) { HANDLE h = CreateThread (NULL, 65536, thr, NULL, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL); if (h) { ok++; CloseHandle (h); } }
  printf ("with %d more threads:\n", ok);
  total ("Global"); total ("Costly");
  ExitProcess (0);
}
