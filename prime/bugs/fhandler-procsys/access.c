/* access() on /proc/sys itself.  */
#include "nt.h"

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct stat st;
  stat ("/proc/sys", &st);
  DIR *d = opendir ("/proc/sys");
  int r = access ("/proc/sys", R_OK | X_OK);
  printf ("%s: opendir(\"/proc/sys\") %s, but access (\"/proc/sys\", R_OK | X_OK) returns %d (%s), mode %#o, uid %d, gid %d; expected 0\n",
	  d && r ? "BUG" : "ok", d ? "works" : "fails", r, r ? strerror (errno) : "-", st.st_mode, st.st_uid, st.st_gid);
}
