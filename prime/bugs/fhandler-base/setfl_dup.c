/* fcntl (F_SETFL) has no effect on the duplicates of the descriptor */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>

static void on_alarm (int sig) {}

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int p[2];
  char c;
  pipe (p);
  int d = dup (p[0]);
  fcntl (d, F_SETFL, O_NONBLOCK);
  printf ("%s O_NONBLOCK of the other descriptor: %s; expected on\n",
	  fcntl (p[0], F_GETFL) & O_NONBLOCK ? "ok" : "BUG",
	  fcntl (p[0], F_GETFL) & O_NONBLOCK ? "on" : "off");
  struct sigaction sa = { .sa_handler = on_alarm };
  sigaction (SIGALRM, &sa, NULL);
  alarm (2);
  errno = 0;
  int n = read (p[0], &c, 1);
  printf ("%s read () from the empty pipe: %d, %s; expected -1, %s\n",
	  errno == EAGAIN ? "ok" : "BUG", n, strerror (errno),
	  strerror (EAGAIN));
  return 0;
}
