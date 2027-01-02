/* After fork(), the child doesn't have the handle behind a DIR.  So readdir()
   there fails, and closedir() can close another file. */
#include "reg.h"
#include <signal.h>
int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  signal (SIGPIPE, SIG_IGN);
  HKEY k = make_key (L"forkdir");
  for (int i = 0; i < 20; i++) { wchar_t n[16]; swprintf (n, 16, L"k%02d", i); sub_key (k, n); }
  RegCloseKey (k);
  DIR *d = opendir (BASE "/forkdir"); struct dirent *e;
  for (int i = 0; i < 5; i++) readdir (d);	/* ".", "..", k00, k01, k02 */
  if (!fork ())
    {
      int n = 0; errno = 0;
      while ((e = readdir (d))) n++;
      printf ("%s: readdir() in the child returned %d more entries (%s), expected 17\n", n == 17 ? "ok" : "BUG", n, strerror (errno));
      _exit (0);
    }
  wait (NULL); closedir (d);
  int broken = 0, hung = 0;
  for (int j = 0; j < 30; j++)
    {
      int x[30]; for (int i = 0; i < j; i++) x[i] = open ("/dev/null", O_RDONLY);
      d = opendir (BASE "/forkdir"); readdir (d);
      for (int i = 0; i < j; i++) close (x[i]);
      pid_t pid = fork ();
      if (!pid)
	{
	  int p[60][2], result = 0;
	  for (int i = 0; i < 60; i++) if (pipe (p[i])) _exit (0);
	  closedir (d);
	  for (int i = 0; i < 60; i++)
	    {
	      char c; fcntl (p[i][0], F_SETFL, O_NONBLOCK);
	      if (write (p[i][1], "x", 1) != 1 || read (p[i][0], &c, 1) != 1) result = 1;
	    }
	  _exit (result);
	}
      int st = 0, t = 0;
      while (waitpid (pid, &st, WNOHANG) == 0 && t++ < 100) usleep (100000);
      if (t > 100) { hung++; kill (pid, SIGKILL); } else if (st) broken++;
      closedir (d);
    }
  printf ("%s: closedir() in the child closed a pipe in %d of 30 children, and %d hung, expected 0\n", broken || hung ? "BUG" : "ok", broken, hung);
  drop_key (L"forkdir");
  return 0;
}
