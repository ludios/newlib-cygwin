#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
/* open() of /proc/self/fd/N for a pipe with or without O_NONBLOCK */
static void h (int s) {}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct sigaction sa = { .sa_handler = h }; sigaction (SIGALRM, &sa, NULL);
  int p[2]; char n[40], c; pipe (p);
  sprintf (n, "/proc/self/fd/%d", p[0]);
  int fd = open (n, O_RDONLY | O_NONBLOCK);
  printf ("open O_RDONLY | O_NONBLOCK: %d, F_GETFL 0x%x\n", fd, fcntl (fd, F_GETFL));
  alarm (2);
  errno = 0;
  int r = read (fd, &c, 1);
  printf ("%s read() from the empty pipe returned %d, %s; expected -1, EAGAIN\n", r == -1 && errno == EAGAIN ? "ok" : "BUG", r, strerror (errno));
  alarm (0);
  /* and the other way round */
  fcntl (p[0], F_SETFL, O_NONBLOCK);
  int fd2 = open (n, O_RDONLY);
  alarm (2); errno = 0;
  r = read (fd2, &c, 1);
  printf ("%s read() through a blocking descriptor returned %d, %s; expected -1, EINTR\n", r == -1 && errno == EINTR ? "ok" : "BUG", r, strerror (errno));
  alarm (0);
}
