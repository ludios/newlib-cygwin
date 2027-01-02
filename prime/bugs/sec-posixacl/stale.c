/* acl_from_text() reads behind the end of a text without permissions, and
   finds those of the text before.  */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <sys/acl.h>
#include <acl/libacl.h>

int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  acl_from_text ("u::rwx,g::r-x,m::rwx,o::r-x,u:1000:rwx");
  errno = 0;
  acl_t a = acl_from_text ("u::rwx,g::r-x,m::rwx,o::r-x,u:1000");
  printf ("%s: acl_from_text (\"...,u:1000\"): %s, expected Invalid argument\n", a ? "BUG" : "ok", a ? acl_to_any_text (a, NULL, ',', TEXT_ABBREVIATE) : strerror (errno));
  return 0;
}
