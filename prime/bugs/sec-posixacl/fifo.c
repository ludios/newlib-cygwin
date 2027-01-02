/* acl_get_file() and acl_set_file() fail for FIFOs.  */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/acl.h>
#include <acl/libacl.h>

int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  unlink ("fifo.p");
  if (mkfifo ("fifo.p", 0644))
    perror ("mkfifo");
  errno = 0;
  acl_t a = acl_get_file ("fifo.p", ACL_TYPE_ACCESS);
  printf ("%s: acl_get_file() of a FIFO: %s, expected an ACL\n", a ? "ok" : "BUG", a ? "an ACL" : strerror (errno));
  a = acl_from_text ("u::rw-,g::r--,g:545:rw-,m::rw-,o::---");
  errno = 0;
  int r = acl_set_file ("fifo.p", ACL_TYPE_ACCESS, a);
  struct stat st;
  printf ("%s: acl_set_file() of a FIFO: %d %s, expected 0\n", r ? "BUG" : "ok", r, r ? strerror (errno) : "");
  stat ("fifo.p", &st);
  printf ("mode %o\n", st.st_mode);
  unlink ("fifo.p");
  return 0;
}
