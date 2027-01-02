/* Several small bugs, each with its own line.  ./small NUMBER shows only one.  */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <malloc.h>
#include <limits.h>
#include <libgen.h>
#include <sys/stat.h>
#include <sys/mman.h>
#ifdef __CYGWIN__
#include <sys/cygwin.h>
#include <windows.h>
#endif
static int only;
#define T(n) if (!only || only == n)
#define RES(bad, ...) do { printf ((bad) ? "BUG: " : "ok: "); printf (__VA_ARGS__); puts (""); } while (0)
int main (int argc, char **argv)
{
  char a[40000], b[40000], *p; int r; struct stat st;
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1) only = atoi (argv[1]);
  mkdir ("/tmp/small", 0755); chdir ("/tmp/small"); mkdir ("d", 0755); close (open ("file", O_CREAT, 0644));
  T(1) { p = getcwd (NULL, 4096); r = malloc_usable_size (p); RES (r < 4096, "getcwd (NULL, 4096) allocated %d bytes, expected at least 4096", r); }
  T(2) { symlink ("loop", "loop"); errno = 0; p = realpath ("loop/../file", b); RES (errno != ELOOP, "realpath (\"loop/../file\") = %s, %s, expected ELOOP", p ? p : "NULL", strerror (errno)); }
  T(3) { p = mmap (0, 131072, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0); mprotect (p + 65536, 65536, PROT_NONE);
	 strcpy (p + 65536 - 4, "abc"); unlink ("short"); errno = 0; r = symlink (p + 65536 - 4, "short"); RES (r, "symlink (\"abc\" at the end of the mapped memory, ...) = %d, %s, expected 0", r, strerror (errno)); }
  T(4) { strcpy (a, "///"); p = basename (a); RES (strcmp (p, "/"), "basename (\"///\") = \"%s\", expected \"/\"", p); }
  T(5) { errno = 0; r = readlink ("loop", b, 0); RES (r != -1, "readlink (\"loop\", buf, 0) = %d, expected -1 and EINVAL", r); }
  T(6) { rename ("moved", "dir"); mkdir ("dir", 0755); close (open ("dir/f", O_CREAT, 0644)); int fd = open ("dir", O_RDONLY | O_DIRECTORY); errno = 0; r = rename ("dir", "moved"); printf ("   rename: %d, %s\n", r, strerror (errno));
	 errno = 0; r = fchdir (fd); RES (r, "fchdir() after rename() of the directory = %d, %s, expected 0", r, strerror (errno)); chdir ("/tmp/small"); close (fd); rename ("moved", "dir"); }
#ifdef __CYGWIN__
  T(10) { mkdir ("/test/s", 0755); unlink ("/test/s/link"); symlink ("/tmp", "/test/s/link"); cygwin_conv_path (CCP_POSIX_TO_WIN_A, "/test/s/link", a, 1000);
	 cygwin_conv_path (CCP_POSIX_TO_WIN_A, "/test/s", a, 1000); sprintf (b, "//localhost/%c$%s/link/../tmp", a[0], a + 2); for (p = b; *p; p++) if (*p == '\\') *p = '/';
	 p = realpath (b, a); RES (!p || strcmp (p, "/tmp"), "realpath (\"%s\") = %s, %s, expected /tmp", b, p ? p : "NULL", strerror (errno)); }
  T(11) { access ("/etc/fstab", F_OK); errno = 0; p = realpath ("\\\\?\\Volume{01234567-89ab-cdef-0123-456789abcdef}\\x", b); RES (p != NULL, "realpath (\"\\\\\\\\?\\\\Volume{...}\\\\x\") = %s, expected NULL and an error", p ? p : "NULL"); }
  T(12) { errno = 0; r = cygwin_conv_path (CCP_WIN_A_TO_POSIX, "\\\\?\\Volume{01234567-89ab-cdef-0123-456789abcdef}\\x", b, sizeof b); RES (r != -1 || errno == 0, "cygwin_conv_path (CCP_WIN_A_TO_POSIX, \"\\\\\\\\?\\\\Volume{...}\\\\x\") = %d, errno %d, expected EINVAL", r, errno); }
  T(13) { close (open ("x:y", O_CREAT, 0644)); cygwin_conv_path (CCP_POSIX_TO_WIN_W | CCP_RELATIVE, "x:y", a, 1000); r = GetFileAttributesW (a);
	 cygwin_conv_path (CCP_POSIX_TO_WIN_W, "x:y", b, 1000); int r2 = GetFileAttributesW (b); RES (r != r2, "cygwin_conv_path (CCP_POSIX_TO_WIN_W | CCP_RELATIVE, \"x:y\") = %ls, which %s, but without CCP_RELATIVE %s", a, r == -1 ? "doesn't exist" : "exists", r2 == -1 ? "doesn't exist" : "exists"); }
  T(14) { cygwin_conv_path (CCP_WIN_A_TO_POSIX, "C:\\d\\x:y\\..\\z", a, 1000); cygwin_conv_path (CCP_WIN_A_TO_POSIX, "C:.\\d", b, 1000); RES (strcmp (a, "/cygdrive/c/d/z") || strstr (b, "/./"), "C:\\d\\x:y\\..\\z = %s, expected /cygdrive/c/d/z; C:.\\d = %s, expected /cygdrive/c/d", a, b); }
  T(15) { int m = mallinfo ().uordblks; for (int i = 0; i < 1000; i++) cygwin_conv_path_list (CCP_WIN_W_TO_POSIX, L"C:\\Windows;C:\\b", NULL, 0); r = mallinfo ().uordblks - m; RES (r > 10000, "1000 calls of cygwin_conv_path_list (CCP_WIN_W_TO_POSIX, ..., NULL, 0) leaked %d bytes, expected 0", r); }
#endif
  return 0;
}
