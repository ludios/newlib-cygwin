/* Where the message of a failed assertion goes if stderr is a socket, a pty,
   or was reopened as another descriptor.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <assert.h>
#include <pty.h>
#include <sys/socket.h>
#include <sys/wait.h>

static void try (int i)
{
  static const char *name[] = { "a socketpair", "a pty", "a pipe" };
  int p[2], n = 0, r;
  char b[1000] = "";
  if (i == 0) socketpair (AF_UNIX, SOCK_STREAM, 0, p);
  if (i == 1) openpty (&p[0], &p[1], NULL, NULL, NULL);
  if (i == 2) pipe (p);
  pid_t pid = fork ();
  if (!pid)
    {
      dup2 (p[1], 2);
      fprintf (stderr, "start\n");
      assert (!"expression");
    }
  close (p[1]);
  while (n < sizeof b - 1 && (r = read (p[0], b + n, sizeof b - 1 - n)) > 0)
    n += r;
  waitpid (pid, NULL, 0);
  close (p[0]);
  char *e = strstr (b, "expression");
  if (!e)
    printf ("BUG: stderr is %s: the message is lost, and only \"start\" arrived, expected both\n", name[i]);
  else if (i == 1 && !strstr (e, "\r\n"))
    printf ("BUG: stderr is %s: the message ends with \\n, expected \\r\\n, like for \"start\"%s\n", name[i], strstr (b, "start\r\n") ? "" : "?");
  else
    printf ("ok: stderr is %s: the message arrived\n", name[i]);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int i = 0; i < 3; i++)
    try (i);
}
