/* connect() and sendto() with an address length larger than struct sockaddr_storage */
#include "net.h"
int main (void)
{
  static char addr[1024];
  struct sockaddr_in a;
  int status;
  INIT;
  server (SOCK_DGRAM, &a);
  memset (addr, 'A', 1024);
  memcpy (addr, &a, sizeof a);
  for (int i = 0; i < 2; i++)
    {
      pid_t pid = fork ();
      if (!pid)
	{
	  int s = socket (AF_INET, SOCK_DGRAM, 0);
	  long n = i ? sendto (s, "x", 1, 0, (struct sockaddr *) addr, sizeof addr)
		     : connect (s, (struct sockaddr *) addr, 1024);
	  printf ("returned %ld, %s\n", n, n < 0 ? strerror (errno) : "");
	  _exit (n < 0 && errno == EINVAL ? 0 : 1);
	}
      waitpid (pid, &status, 0);
      printf ("%s: %s() with an address of %zu bytes: %s %d, expected EINVAL\n", status ? "BUG" : "ok",
	      i ? "sendto" : "connect", sizeof addr, WIFSIGNALED (status) ? "killed by signal" : "exit status",
	      WIFSIGNALED (status) ? WTERMSIG (status) : WEXITSTATUS (status));
    }
}
