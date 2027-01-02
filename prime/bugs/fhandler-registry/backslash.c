/* A value named A\B is taken for the subkey B of the subkey A. */
#include "reg.h"
int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  HKEY k = make_key (L"backslash"); sub_key (k, L"A\\B"); set_value (k, L"A\\B", REG_SZ, L"x", 4); set_value (k, L"C\\D", REG_SZ, L"x", 4); RegCloseKey (k);
  DIR *d = opendir (BASE "/backslash"); struct dirent *e;
  while ((e = readdir (d)))
    if (strchr (e->d_name, '%'))
      {
	char p[1000]; struct stat st; snprintf (p, sizeof p, "%s/backslash/%s", BASE, e->d_name);
	int r = lstat (p, &st), fd = open (p, O_RDONLY); char b[10]; errno = 0; ssize_t n = read (fd, b, 10);
	printf ("%s: readdir(): \"%s\", d_type %s; lstat(): %s; read(): %zd %s\n", r || !S_ISREG (st.st_mode) ? "BUG" : "ok", e->d_name, e->d_type == DT_REG ? "file" : "?", r ? "fails" : S_ISDIR (st.st_mode) ? "a directory" : "a file", n, strerror (errno));
      }
  closedir (d); drop_key (L"backslash"); return 0;
}
