/* connect() needs write permission for the socket's file on Linux, but only read permission here. */
#include "u.h"
int main (void)
{
  START ();
  pid_t pid = echo_server ("perm.sock");
  if (chmod ("perm.sock", 0444)) perror ("chmod");
  struct stat st; stat ("perm.sock", &st);
  int fd = socket (AF_UNIX, SOCK_STREAM, 0);
  int r = connect_to (fd, "perm.sock"), e = errno;
  printf ("%s: mode %o, access(W_OK) = %d, connect() = %d (%s), expected -1 (Permission denied)\n",
	  r == 0 ? "BUG" : "ok", st.st_mode & 07777, access ("perm.sock", W_OK), r, err (r ? e : 0));
  kill (pid, SIGKILL); unlink ("perm.sock");
}
