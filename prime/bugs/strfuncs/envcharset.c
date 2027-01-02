/* With LC_ALL=en_US.ISO-8859-1, a program that doesn't call setlocale() can't
   open the file whose name it gets as an argument. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <locale.h>
#include <sys/wait.h>
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc == 2)
    {
      int fd = open (argv[1], O_RDONLY);
      printf ("%s: open (argv[1]) without setlocale(): %s, expected: success\n", fd < 0 ? "BUG" : "ok", fd < 0 ? strerror (errno) : "success");
      return fd < 0;
    }
  setenv ("LC_ALL", "en_US.ISO-8859-1", 1); setlocale (LC_ALL, "");
  char dir[] = "/tmp/envcharsetXXXXXX"; mkdtemp (dir); chdir (dir);
  close (open ("\xe4.txt", O_CREAT | O_RDWR, 0666));
  if (!fork ()) { execl ("/proc/self/exe", "envcharset", "\xe4.txt", NULL); _exit (2); }
  int s; wait (&s);
  unlink ("\xe4.txt"); chdir ("/"); rmdir (dir);
  return s != 0;
}
