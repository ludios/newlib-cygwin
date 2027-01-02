/* A program that is linked with cygstdc++-6.dll loads another DLL with this file
   name from another directory. From then on, fork() always fails. */
#include <iostream>
extern "C" {
#include "dlltest.h"
}

int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  std::cout << "linked with libstdc++" << std::endl;
  mkdir ("a", 0755);
  copy ("/bin/cygz.dll", "a/cygstdc++-6.dll");
  for (int i = 0; i < 2; ++i)
    {
      pid_t pid = fork ();
      if (pid == 0) _exit (0);
      int e = errno;
      if (pid > 0) wait (NULL);
      printf ("%s: fork() %s dlopen(): %s, expected success\n", pid < 0 ? "BUG" : "ok", i ? "after" : "before", pid < 0 ? strerror (e) : "success");
      if (!i && !dlopen ("./a/cygstdc++-6.dll", RTLD_NOW)) printf ("dlopen: %s\n", dlerror ());
    }
}
