/* A program that doesn't call setlocale() can't use a directory with a
   non-ASCII name if LC_ALL names another charset than UTF-8. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc == 1)
    {
      mkdir ("/tmp/u\xc3\xa4", 0755);
      chdir ("/tmp/u\xc3\xa4");
      close (open ("file", O_CREAT | O_RDWR, 0644));
      if (!fork ())
	{
	  setenv ("LC_ALL", "de_DE.ISO-8859-1", 1);
	  execl ("/proc/self/exe", "cwd", "child", (char *) 0);
	  _exit (1);
	}
      wait (0);
      unlink ("file");
      chdir ("/");
      rmdir ("/tmp/u\xc3\xa4");
      return 0;
    }
  struct stat st;
  char cwd[4096];
  int e1 = stat (".", &st) ? errno : 0;
  int e2 = access ("file", R_OK) ? errno : 0;
  getcwd (cwd, sizeof cwd);
  int e3 = chdir (cwd) ? errno : 0;
  printf ("%s stat(\".\"): %s; access(\"file\"): %s; chdir(getcwd()): %s; expected: all Success\n",
	  e1 || e2 || e3 ? "BUG" : "ok", strerror (e1), strerror (e2), strerror (e3));
}
