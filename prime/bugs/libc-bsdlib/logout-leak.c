/* logout() of a line that isn't in utmp leaves utmp open.  If the program
   closes descriptors that it doesn't know, and opens a file, login() later
   writes into that file.  */
#include "ut.h"

int
main (void)
{
  struct utmp u;
  char got[100], buf[2000];
  int before, after, fd;

  fresh ();
  append ("pty7", "7", "alice");
  before = open ("/dev/null", O_RDONLY);
  close (before);
  logout ("pty9");
  after = open ("/dev/null", O_RDONLY);
  close (after);
  sprintf (got, "%d", after - before);
  result (after != before, "descriptors that logout() left open", got, "0");

  for (fd = 3; fd < 20; fd++)
    close (fd);
  fd = open ("data", O_RDWR | O_CREAT | O_TRUNC, 0600);
  memset (buf, 'x', sizeof buf);
  write (fd, buf, sizeof buf);
  fill (&u, "pty8", "8", "bob");
  login (&u);
  int open_still = fcntl (fd, F_GETFD) != -1;
  struct stat st;
  stat ("data", &st);
  sprintf (got, "%d bytes, descriptor %s", (int) st.st_size,
	   open_still ? "open" : "closed");
  result (st.st_size != 2000 || !open_still, "a data file after login()", got,
	  "2000 bytes, descriptor open");
  unlink ("data");
  return 0;
}
