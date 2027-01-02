/* acl_delete_entry() doesn't count the deleted entries.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <sys/acl.h>
#include <acl/libacl.h>

int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  acl_t a = acl_from_text ("u::rwx,u:1000:rwx,g::r-x,m::rwx,o::r-x");
  acl_t want = acl_from_text ("u::rwx,g::r-x,o::r-x");
  acl_entry_t e;
  acl_tag_t tag;
  for (int r = acl_get_entry (a, ACL_FIRST_ENTRY, &e); r == 1; r = acl_get_entry (a, ACL_NEXT_ENTRY, &e))
    {
      acl_get_tag_type (e, &tag);
      if ((tag == ACL_USER || tag == ACL_MASK) && acl_delete_entry (a, e))
	perror ("acl_delete_entry");
    }
  /* Now a has the same 3 entries as want.  */
  int n = acl_entries (a);
  printf ("%s: acl_entries() %d, expected 3\n", n == 3 ? "ok" : "BUG", n);
  ssize_t s = acl_size (a), sw = acl_size (want);
  printf ("%s: acl_size() %zd, expected %zd\n", s == sw ? "ok" : "BUG", s, sw);
  int c = acl_cmp (a, want);
  printf ("%s: acl_cmp() with an equal ACL %d, expected 0\n", c == 0 ? "ok" : "BUG", c);
  void *buf = malloc (s);
  memset (buf, 0x55, s);
  if (acl_copy_ext (buf, a, s) < 0)
    perror ("acl_copy_ext");
  acl_t b = acl_copy_int (buf);
  printf ("%s: acl_copy_ext() and acl_copy_int() give %d entries, valid: %s, expected 3, yes\n",
	  acl_entries (b) == 3 && !acl_valid (b) ? "ok" : "BUG", acl_entries (b), acl_valid (b) ? "no" : "yes");
  errno = 0;
  char *t = acl_to_any_text (a, NULL, ',', TEXT_ABBREVIATE);
  printf ("%s: acl_to_any_text() %s, expected u::rwx,g::r-x,o::r-x\n", t && !strcmp (t, "u::rwx,g::r-x,o::r-x") ? "ok" : "BUG", t ? t : strerror (errno));
  return 0;
}
