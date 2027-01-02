/* truncate() opens and closes the file, which drops the fcntl() locks of the process. */
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("tl.file", O_CREAT | O_RDWR | O_TRUNC, 0644), s;
  write (fd, "data", 4);
  struct flock fl = { .l_type = F_WRLCK, .l_whence = SEEK_SET };
  if (fcntl (fd, F_SETLK, &fl)) { perror ("lock"); return 1; }
  if (truncate ("tl.file", 1)) { perror ("truncate"); return 1; }
  pid_t pid = fork ();
  if (!pid)
    _exit (fcntl (fd, F_SETLK, &fl) ? 0 : 1);
  waitpid (pid, &s, 0);
  printf ("%s: after truncate(), another process %s lock the file that we have locked with fcntl(), expected: cannot\n", s ? "BUG" : "ok", s ? "can" : "cannot");
  unlink ("tl.file");
  return 0;
}
