/* ACL_TYPE_DEFAULT for what isn't a directory: wrong errnos.  */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/acl.h>
#include <acl/libacl.h>

static void check (const char *what, int ok, int want)
{
  int e = errno;
  printf ("%s: %s: %s, expected %s\n", (ok ? 0 : e) == want ? "ok" : "BUG", what, ok ? "success" : strerror (e), want ? strerror (want) : "success");
}
int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  close (open ("noent.f", O_CREAT | O_RDWR, 0644));
  acl_t a = acl_from_text ("u::rwx,g::r-x,o::r-x");
  check ("acl_delete_def_file (missing file)", !acl_delete_def_file ("noent.x"), ENOENT);
  check ("acl_get_file (missing file, ACL_TYPE_DEFAULT)", !!acl_get_file ("noent.x", ACL_TYPE_DEFAULT), ENOENT);
  check ("acl_set_file (missing file, ACL_TYPE_DEFAULT)", !acl_set_file ("noent.x", ACL_TYPE_DEFAULT, a), ENOENT);
  check ("acl_get_file (file, ACL_TYPE_DEFAULT)", !!acl_get_file ("noent.f", ACL_TYPE_DEFAULT), EACCES);
  check ("acl_set_file (file, ACL_TYPE_DEFAULT)", !acl_set_file ("noent.f", ACL_TYPE_DEFAULT, a), EACCES);
  check ("acl_delete_def_file (file)", !acl_delete_def_file ("noent.f"), 0);
  return 0;
}
