/* setlocale() never returns for an alias whose locale isn't supported. */
#include <locale.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

int main ()
{
  static const char file[] = "/usr/share/locale/locale.alias";
  int st;
  setvbuf (stdout, NULL, _IONBF, 0);
  rename (file, "/tmp/locale.alias");
  mkdir ("/usr/share/locale", 0755);
  FILE *f = fopen (file, "w");
  fputs ("yiddish yi_US.CP1255\n", f);	/* glibc has yi_US, Windows doesn't. */
  fclose (f);
  if (!fork ())
    {
      alarm (5);
      _exit (setlocale (LC_ALL, "yiddish") ? 1 : 0);
    }
  wait (&st);
  unlink (file);
  rename ("/tmp/locale.alias", file);
  printf ("%s setlocale (LC_ALL, \"yiddish\") %s, expected NULL\n", st ? "BUG" : "ok",
	  WIFSIGNALED (st) ? "hadn't returned after 5 seconds" : st ? "succeeded" : "returned NULL");
}
