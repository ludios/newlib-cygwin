/* Cygwin's symlinks on a real file system, seen through /proc/sys.  */
#include "nt.h"
#include <sys/cygwin.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char here[1000], path[1200], p[1300];
  struct stat st;
  mkdir ("rp.d", 0700);
  mkdir ("rp.d/dir", 0700);
  close (open ("rp.d/dir/file", O_CREAT | O_WRONLY, 0600));
  unlink ("rp.d/link");
  symlink ("dir", "rp.d/link");
  cygwin_conv_path (CCP_POSIX_TO_WIN_A, "rp.d", here, sizeof here);
  for (char *c = here; *c; c++)
    if (*c == '\\')
      *c = '/';
  sprintf (path, "/proc/sys/GLOBAL??/%s", here);

  sprintf (p, "%s/link", path);
  int r = lstat (p, &st);
  printf ("%s: lstat (\"%s\") returns %d, mode %#o, expected 0, mode %#o\n", r || !S_ISLNK (st.st_mode) ? "BUG" : "ok", p, r, st.st_mode, S_IFLNK | 0777);
  sprintf (p, "%s/link/file", path);
  int fd = open (p, O_RDONLY);
  printf ("%s: open (\"%s\") returns %d (%s), expected: works\n", fd < 0 ? "BUG" : "ok", p, fd, fd < 0 ? strerror (errno) : "-");
  sprintf (p, "%s/link/nonexistent", path);
  r = stat (p, &st);
  printf ("%s: stat (\"%s\") returns %d, mode %#o, expected -1, ENOENT\n", r == 0 ? "BUG" : "ok", p, r, r ? 0 : st.st_mode);
  strcpy (p, "/proc/sys/GLOBAL??/UNC/localhost/no-such-share");
  r = stat (p, &st);
  printf ("%s: stat (\"%s\") returns %d, mode %#o, expected -1, ENOENT\n", r == 0 ? "BUG" : "ok", p, r, r ? 0 : st.st_mode);
  sprintf (p, "%s/dir/file", path);
  fd = open (p, O_RDONLY);
  printf ("(open (\"%s\") returns %d)\n", p, fd);
}
