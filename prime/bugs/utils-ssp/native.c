/* A Windows program without Cygwin and without a C library, for ssp to run.
   (ssp ends Cygwin's own programs while they start, see exception.sh.) Compile
   it with CC_ARGS="-nostdlib -Wl,--entry=start -lkernel32". What it does
   depends on its first argument. */
#include <windows.h>

static void
say (const char *s)
{
  DWORD n;
  WriteFile (GetStdHandle (STD_OUTPUT_HANDLE), s, lstrlenA (s), &n, NULL);
}

#define ON OutputDebugStringA ("ssp on")
#define OFF OutputDebugStringA ("ssp off")

static LONG CALLBACK
handler (EXCEPTION_POINTERS *e)
{
  return e->ExceptionRecord->ExceptionCode == 0xe0000001
	 ? EXCEPTION_CONTINUE_EXECUTION : EXCEPTION_CONTINUE_SEARCH;
}

static HANDLE go, ready;
static volatile LONG running;

static DWORD WINAPI
waiter (void *arg)
{
  InterlockedIncrement (&running);
  WaitForSingleObject (arg, INFINITE);
  return 0;
}

/* Returns 5. Begins with "push %rbp", as functions do without optimization. */
__attribute__ ((noinline, optimize ("no-omit-frame-pointer"))) static DWORD WINAPI
simple (void *arg)
{
  Sleep (0);
  return 5;
}

__attribute__ ((noinline, aligned (16))) void
called (void)
{
  asm volatile ("nop");
}

__attribute__ ((noinline)) static void
call_it (int n)
{
  while (n-- > 0)
    called ();
}

static DWORD WINAPI
caller (void *arg)
{
  SetEvent (ready);
  WaitForSingleObject (go, INFINITE);
  ON;
  call_it (200);
  OFF;
  return 0;
}

/* Calls called() 50 times after the thread before it has ended. */
static DWORD WINAPI
late (void *arg)
{
  ON;
  call_it (50);
  SetEvent (ready);
  WaitForSingleObject (go, INFINITE);
  call_it (50);
  OFF;
  return 0;
}

__attribute__ ((noinline, aligned (16))) void
loop (unsigned n)
{
  asm volatile (".p2align 4; 1: dec %0; jnz 1b" : "+r" (n));
}

void
start (void)
{
  char *arg = GetCommandLineA ();
  char msg[200];
  HANDLE t, t2, h[120];
  DWORD code, id;
  int i;

  while (*arg && *arg != ' ')
    arg++;
  while (*arg == ' ')
    arg++;

  if (!lstrcmpA (arg, "exception"))
    {
      AddVectoredExceptionHandler (1, handler);
      RaiseException (0xe0000001, 0, 0, NULL);
      Sleep (3000);
      say ("went on after the exception\n");
    }
  else if (!lstrcmpA (arg, "thread"))
    {
      ON;
      t = CreateThread (NULL, 0, simple, NULL, 0, &id);
      WaitForSingleObject (t, INFINITE);
      OFF;
      GetExitCodeThread (t, &code);
      wsprintfA (msg, "the thread returned %u\n", code);
      say (msg);
    }
  else if (!lstrcmpA (arg, "loop"))
    {
      ON;
      loop (65536 + 100);
      OFF;
      say ("looped\n");
    }
  else if (!lstrcmpA (arg, "dlls"))
    {
      for (i = 0; i < 120; i++)
	{
	  HMODULE m = LoadLibraryA ("version.dll");
	  FreeLibrary (m);
	}
      say ("loaded a DLL 120 times\n");
    }
  else if (!lstrcmpA (arg, "unc"))
    {
      say (LoadLibraryA ("\\\\?\\C:\\Windows\\System32\\version.dll")
	   ? "loaded version.dll\n" : "no DLL\n");
      say (LoadLibraryA ("\\\\localhost\\c$\\Windows\\System32\\winmm.dll")
	   ? "loaded winmm.dll\n" : "no DLL\n");
    }
  else if (!lstrcmpA (arg, "user32"))
    {
      ON;
      wsprintfA (msg, "%d %s", 1, "x");
      OFF;
      say ("called wsprintfA()\n");
    }
  else if (!lstrcmpA (arg, "env"))
    say (GetEnvironmentVariableA ("SSPTEST", msg, 100) ? "SSPTEST is set\n" : "SSPTEST isn't set\n");
  else if (!lstrcmpA (arg, "threads"))
    {
      go = CreateEventA (NULL, TRUE, FALSE, NULL);
      for (i = 0; i < 120; i++)
	h[i] = CreateThread (NULL, 0, waiter, go, 0, &id);
      while (running < 120)
	Sleep (10);
      SetEvent (go);
      for (i = 0; i < 120; i++)
	WaitForSingleObject (h[i], INFINITE);
      say ("started 120 threads\n");
    }
  else if (!lstrcmpA (arg, "late"))
    {
      HANDLE end = CreateEventA (NULL, TRUE, FALSE, NULL);
      go = CreateEventA (NULL, TRUE, FALSE, NULL);
      ready = CreateEventA (NULL, TRUE, FALSE, NULL);
      t = CreateThread (NULL, 0, waiter, end, 0, &id);
      t2 = CreateThread (NULL, 0, late, NULL, 0, &id);
      WaitForSingleObject (ready, INFINITE);
      SetEvent (end);
      WaitForSingleObject (t, INFINITE);
      SetEvent (go);
      WaitForSingleObject (t2, INFINITE);
      say ("called called() 100 times\n");
    }
  else if (!lstrcmpA (arg, "calls"))
    {
      go = CreateEventA (NULL, TRUE, FALSE, NULL);
      for (i = 0; i < 2; i++)
	{
	  ready = CreateEventA (NULL, TRUE, FALSE, NULL);
	  h[i] = CreateThread (NULL, 0, caller, NULL, 0, &id);
	  WaitForSingleObject (ready, INFINITE);
	}
      SetEvent (go);
      WaitForMultipleObjects (2, h, TRUE, INFINITE);
      say ("called called() 400 times\n");
    }
  else if (!lstrcmpA (arg, "calls1"))
    {
      ON;
      call_it (400);
      OFF;
      say ("called called() 400 times\n");
    }
  else if (*arg)
    {
      say ("arguments: ");
      say (arg);
      say ("\n");
    }
  else
    say ("no arguments\n");
  ExitProcess (0);
}
