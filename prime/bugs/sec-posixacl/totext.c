/* acl_to_text() sorts the entries of the ACL, so entries that the program got
   before become other ones.  It also refuses ACLs that aren't complete.  */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <sys/acl.h>
#include <acl/libacl.h>

int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  acl_t a = acl_init (3);
  acl_entry_t other, user, group;
  acl_permset_t p;
  acl_tag_t tag;
  acl_create_entry (&a, &other); acl_set_tag_type (other, ACL_OTHER);
  acl_create_entry (&a, &group); acl_set_tag_type (group, ACL_GROUP_OBJ);
  acl_create_entry (&a, &user); acl_set_tag_type (user, ACL_USER_OBJ);
  acl_to_text (a, NULL);
  acl_get_permset (user, &p);
  acl_add_perm (p, ACL_READ | ACL_WRITE);
  acl_get_tag_type (user, &tag);
  char *t = acl_to_any_text (a, NULL, ',', TEXT_ABBREVIATE);
  printf ("%s: after acl_to_text(), adding rw to the entry of the owner gives %s, expected u::rw-,g::---,o::---\n",
	  !strcmp (t, "u::rw-,g::---,o::---") ? "ok" : "BUG", t);

  a = acl_init (1);
  acl_create_entry (&a, &user); acl_set_tag_type (user, ACL_USER_OBJ);
  errno = 0;
  t = acl_to_text (a, NULL);
  printf ("%s: acl_to_text() with only user::--- gives %s, expected user::---\n", t ? "ok" : "BUG", t ? t : strerror (errno));
  ssize_t len;
  t = acl_to_text (acl_init (0), &len);
  printf ("%s: acl_to_text() of an empty ACL gives %zd bytes, expected 0\n", len ? "BUG" : "ok", len);
  return 0;
}
