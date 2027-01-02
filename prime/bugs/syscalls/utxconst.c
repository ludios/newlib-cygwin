/* getutxid() etc. write into their argument, which is const. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <utmpx.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static const struct utmpx id = { .ut_type = BOOT_TIME };
  struct utmpx u = { .ut_type = BOOT_TIME };
  close (open ("uc.utmp", O_CREAT | O_RDWR | O_TRUNC, 0644));
  utmpxname ("uc.utmp");
  setutxent (); pututxline (&u);
  setutxent (); errno = 0;
  struct utmpx *p = getutxid (&id);
  printf ("%s: getutxid (&static_const_struct) returned %s, %s, expected the entry\n", p ? "ok" : "BUG", p ? "the entry" : "NULL", p ? "no error" : strerror (errno));
  endutxent (); unlink ("uc.utmp");
  return 0;
}
