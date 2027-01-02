/* Link with -mwindows, so that the program has no console, and a failed
   assertion opens a message box.  The names of the file and the function have
   ordinary lengths for C++.  With an argument, they are short.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include <memory>
#include <unistd.h>
#include <signal.h>
#include <pthread.h>
#include <sys/wait.h>
#include <assert.h>
#ifdef __CYGWIN__
#include <windows.h>
static BOOL CALLBACK close_box (HWND w, LPARAM)
{
  DWORD pid;
  char c[50] = "";
  GetWindowThreadProcessId (w, &pid);
  GetClassNameA (w, c, sizeof c);
  if (pid == GetCurrentProcessId () && !strcmp (c, "#32770"))
    PostMessageA (w, WM_CLOSE, 0, 0);	/* as if the user clicks on OK */
  return TRUE;
}
#endif
static void *user (void *)
{
  for (;;)
    {
      usleep (300000);
#ifdef __CYGWIN__
      EnumWindows (close_box, 0);
#endif
    }
}

#line 12 "a.cc"
static void *f (void *) { int n = 0; assert (n > 0); return NULL; }

#line 1234 "/usr/src/ports/example/example-1.2.3-1.x86_64/src/example-1.2.3/src/widgets/table/selection_model.cc"
template<class Key, class Value> struct table
{
  std::vector<std::pair<Key, Value>> v;
  static void *find_first_selected_item (void *)
  {
    int n = 0;
    assert (n > 0);
    return NULL;
  }
};

int main (int argc, char **)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t pid = fork ();
  if (!pid)
    {
      pthread_t t;
      pthread_create (&t, NULL, user, NULL);
      pthread_create (&t, NULL, argc > 1 ? f : table<std::string, std::shared_ptr<std::vector<std::string>>>::find_first_selected_item, NULL);
      pthread_join (t, NULL);
      _exit (1);
    }
  int st = -1;
  waitpid (pid, &st, 0);
  bool ok = WIFSIGNALED (st) && WTERMSIG (st) == SIGABRT;
  printf ("%s: a failed assertion ended the program with status %#x, expected SIGABRT (%#x)\n", ok ? "ok" : "BUG", st, SIGABRT);
}
