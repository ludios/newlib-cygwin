/* Forms of ACLs that acl(5) and POSIX.1e allow, but acl_from_text() refuses.  */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <sys/acl.h>
#include <acl/libacl.h>

int main ()
{
  static const char *text[] = {
    "u::rwx,g::rx,o::r",
    "u::rwx,g::r-x,o::-",
    "user::rwx,group::r-x,other::r--",
    "user::rwx",
    "u::rwx, g::r-x, o::r--",
    "u::rwx\ng::r-x\no::r--\n",
    "user::rwx\ngroup::r-x   # comment\nother::r--\n",
    "u::rwx,g::r-x,o:r--",
  };
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int i = 0; i < 8; ++i)
    {
      errno = 0;
      acl_t a = acl_from_text (text[i]);
      printf ("%s: acl_from_text (\"", a ? "ok" : "BUG");
      for (const char *p = text[i]; *p; ++p)
	*p == '\n' ? fputs ("\\n", stdout) : putchar (*p);
      printf ("\"): %s, expected an ACL\n", a ? "an ACL" : strerror (errno));
    }
  return 0;
}
