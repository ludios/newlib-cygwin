/* If the last entry of a text has no permissions and no second colon,
   acl_from_text() reads behind the end of the text, where the previous text
   can still be. */
#include <stdio.h>
#include <errno.h>
#include <sys/acl.h>
#include <acl/libacl.h>

int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  acl_from_text ("u::rwx,o::r--,g::rwx");
  errno = 0;
  acl_t a = acl_from_text ("u::r--,o::---,g:");
  int e = errno;
  mode_t m = 0;
  if (a)
    {
      acl_equiv_mode (a, &m);
      printf ("BUG: acl_from_text(\"u::r--,o::---,g:\") returned an ACL with mode 0%o (expected: NULL, errno %d)\n", m, EINVAL);
    }
  else
    printf ("ok: acl_from_text() returned NULL, errno %d\n", e);
  return 0;
}
