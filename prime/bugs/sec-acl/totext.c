/* acl_to_text() fails for an ACL from which an entry was deleted, and for one
   that isn't complete yet. It returns "\n" for an empty one. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <sys/acl.h>
#include <acl/libacl.h>

static void check (const char *what, acl_t a, const char *want)
{
  errno = 0;
  char *t = acl_to_text (a, NULL);
  printf ("%s: %s: acl_to_text() returned ", t && !strcmp (t, want) ? "ok" : "BUG", what);
  if (!t)
    printf ("NULL, errno %d", errno);
  for (char *p = t; p && *p; ++p)
    printf (*p == '\n' ? "\\n" : "%c", *p);
  printf (" (expected: ");
  for (const char *p = want; *p; ++p)
    printf (*p == '\n' ? "\\n" : "%c", *p);
  puts (")");
}

int main ()
{
  acl_entry_t e;
  acl_tag_t tag;

  setvbuf (stdout, NULL, _IONBF, 0);
  acl_t a = acl_from_text ("u::rwx,u:12345678:rwx,g::r-x,m::rwx,o::r--");
  for (int r = acl_get_entry (a, ACL_FIRST_ENTRY, &e); r == 1; r = acl_get_entry (a, ACL_NEXT_ENTRY, &e))
    {
      acl_get_tag_type (e, &tag);
      if (tag == ACL_USER || tag == ACL_MASK)
	acl_delete_entry (a, e);
    }
  printf ("acl_valid() after deleting the user and the mask: %d\n", acl_valid (a));
  check ("entries deleted", a, "user::rwx\ngroup::r-x\nother::r--\n");
  check ("only a user entry", acl_from_text ("u:12345678:rwx"), "user:12345678:rwx\n");
  check ("no entries", acl_init (1), "");
  return 0;
}
