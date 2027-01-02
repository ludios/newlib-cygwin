/* After dup() of a value below HKEY_CLASSES_ROOT, lseek() can fail. */
#include "reg.h"
int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  DIR *d = opendir ("/proc/registry/HKEY_CURRENT_USER/Software/Classes"); struct dirent *e; int tried = 0, bad = 0;
  while ((e = readdir (d)))
    {
      if (e->d_name[0] == '.' && (!e->d_name[1] || e->d_name[1] == '.') || e->d_type != DT_DIR) continue;
      char p[1000], q[1400], r[1400]; snprintf (p, sizeof p, "/proc/registry/HKEY_CLASSES_ROOT/%s", e->d_name);
      DIR *d2 = opendir (p); struct dirent *e2; if (!d2) continue;
      while ((e2 = readdir (d2)))
	if (e2->d_type == DT_REG)
	  {
	    snprintf (q, sizeof q, "%s/%s", p, e2->d_name); snprintf (r, sizeof r, "/proc/registry/HKEY_CURRENT_USER/Software/Classes/%s/%s", e->d_name, e2->d_name);
	    if (!access (r, F_OK)) continue;
	    tried++;
	    int fd = open (q, O_RDONLY), fd2 = dup (fd); errno = 0;
	    off_t o = lseek (fd, 0, SEEK_SET), o2 = lseek (fd2, 0, SEEK_SET); int er = errno;
	    if (o2 < 0 || o < 0) { if (!bad++) printf ("BUG: %s: lseek() of the descriptor: %lld, of its dup(): %lld (%s), expected 0\n", q, (long long) o, (long long) o2, strerror (er)); }
	    close (fd); close (fd2);
	  }
      closedir (d2);
    }
  printf ("tried %d, bad %d\n", tried, bad);
  return 0;
}
