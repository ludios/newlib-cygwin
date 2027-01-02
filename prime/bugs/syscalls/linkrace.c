/* linkat (fd, "", ..., AT_EMPTY_PATH) uses the fhandler after giving up its reference. Needs a DLL with "Sleep (500);" before "return fh->link (newpath);". */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <pthread.h>
#include <sys/stat.h>
#include <sys/wait.h>
static int fd;
static void *closer (void *arg)
{
  usleep (100000); close (fd);
  for (int i = 0; i < 20; i++) open (i % 2 ? "/dev/null" : "lr.other", O_RDONLY);
  return NULL;
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct stat a, b; int s;
  unlink ("lr.new");
  close (open ("lr.other", O_CREAT | O_RDWR, 0644));
  fd = open ("lr.file", O_CREAT | O_RDWR, 0644); fstat (fd, &a);
  pid_t pid = fork ();
  if (!pid)
    {
      pthread_t t; pthread_create (&t, NULL, closer, NULL);
      int r = linkat (fd, "", AT_FDCWD, "lr.new", AT_EMPTY_PATH), e = errno;
      if (!r) { stat ("lr.new", &b); printf ("linkat succeeded, %s file\n", a.st_ino == b.st_ino ? "the right" : "ANOTHER"); _exit (a.st_ino != b.st_ino); }
      printf ("linkat failed: %s\n", strerror (e)); _exit (1);
    }
  waitpid (pid, &s, 0);
  printf ("%s: linkat (fd, \"\", AT_EMPTY_PATH) while another thread closes fd: status 0x%x, expected 0\n", s ? "BUG" : "ok", s);
  return 0;
}
