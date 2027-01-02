/* cygwin_conv_path_list (CCP_POSIX_TO_WIN_W) ignores the size of the buffer */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <sys/cygwin.h>
int main (void)
{
  char d[251], a[300]; int i; ssize_t size, r; size_t n; wchar_t *w; int bad = 0;
  setvbuf (stdout, NULL, _IONBF, 0);
  memset (d, 'd', 250); d[250] = 0;
  mkdir ("/test/x", 0755); chdir ("/test/x"); for (i = 0; i < 4; i++) { mkdir (d, 0755); chdir (d); }
  char *c = getcwd (NULL, 0); unlink ("/test/longlink"); symlink (c, "/test/longlink"); chdir ("/");
  /* As documented: ask for the size, then convert.  */
  size = cygwin_conv_path_list (CCP_POSIX_TO_WIN_W, "/test/longlink:/bin", NULL, 0);
  w = calloc (1, 1 << 20); memset (w, 0x5a, 1 << 20); errno = 0;
  r = cygwin_conv_path_list (CCP_POSIX_TO_WIN_W, "/test/longlink:/bin", w, size);
  for (n = 1 << 20; n && ((char *) w)[n - 1] == 0x5a; n--); 
  printf ("   W: size %zd, returned %zd, errno %d, %zu bytes written\n", size, r, errno, n);
  if (n > size) bad = 1, printf ("BUG: cygwin_conv_path_list (CCP_POSIX_TO_WIN_W, ..., %zd) wrote %zu bytes, expected at most %zd and ENOSPC\n", size, n, size);
  /* One byte too much */
  cygwin_conv_path (CCP_POSIX_TO_WIN_A, "/tmp", a, sizeof a); n = strlen (a) + 1; memset (a, 'Z', sizeof a); errno = 0;
  r = cygwin_conv_path_list (CCP_POSIX_TO_WIN_A, "/tmp:/etc", a, n);
  if (a[n] != 'Z') bad = 1, printf ("BUG: cygwin_conv_path_list (CCP_POSIX_TO_WIN_A, \"/tmp:/etc\", buf, %zu) changed buf[%zu]\n", n, n);
  if (r == -1) printf ("   errno %d, expected ENOSPC = %d\n", errno, ENOSPC);
  /* Empty list: the size is computed from what is behind the string */
  char *m = mmap (0, 131072, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
  strcpy (m, ""); strcpy (m + 1, "a:b:c:d:e:f:g:h"); ssize_t s1 = cygwin_conv_path_list (CCP_POSIX_TO_WIN_A, m, NULL, 0);
  strcpy (m + 1, ""); ssize_t s2 = cygwin_conv_path_list (CCP_POSIX_TO_WIN_A, m, NULL, 0);
  if (s1 != s2) printf ("BUG: size for the list \"\" depends on the memory behind it: %zd or %zd\n", s1, s2);
  if (!bad) puts ("ok");
  return 0;
}
