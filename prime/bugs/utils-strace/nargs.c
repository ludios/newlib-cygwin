/* Prints its arguments. A program without Cygwin's DLL: see bugs.md for how to
   compile it. */
#include <windows.h>
#include <shellapi.h>

static void
print (const WCHAR *s)
{
  char out[1000];
  DWORD n = WideCharToMultiByte (CP_UTF8, 0, s, -1, out, sizeof out, NULL, NULL);
  WriteFile (GetStdHandle (STD_OUTPUT_HANDLE), out, n - 1, &n, NULL);
}

void
start (void)
{
  int argc;
  WCHAR **argv = CommandLineToArgvW (GetCommandLineW (), &argc);
  for (int i = 1; i < argc; i++)
    print (L"["), print (argv[i]), print (L"]");
  print (L"\n");
  ExitProcess (0);
}
