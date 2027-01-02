/* dlopen() and dlsym() can fail without setting errno, from which dlerror()
   makes its text. */
#include "lib.h"

static void check (const char *what, void *p, const char *wrong)
{
  char *e = dlerror ();
  printf ("%s: after %s, dlerror() returned \"%s\"\n", p || !e || strstr (e, wrong) ? "BUG" : "ok", what, e ? e : "NULL");
}

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static char name[5001];
  memset (name, 'a', sizeof name - 1); name[0] = '/';
  void *p;
  errno = 0; p = dlopen (name, RTLD_LAZY); check ("dlopen() of a name of 5000 characters", p, "No error");
  errno = EAGAIN; p = dlopen (name, RTLD_LAZY); check ("the same with errno = EAGAIN", p, strerror (EAGAIN));
  errno = 0; p = dlsym (RTLD_DEFAULT, "no_such_symbol"); check ("dlsym (RTLD_DEFAULT, \"no_such_symbol\")", p, "No error");
  p = dlsym (dlopen (LIB, RTLD_LAZY), "no_such_symbol"); check ("dlsym (handle, \"no_such_symbol\")", p, "No such process");
}
