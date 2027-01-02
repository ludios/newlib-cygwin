/* spawn.c: start programs with exec(), spawn(), popen() and system()

   What they do with descriptors is in descriptors.c, and the arguments that
   Cygwin's programs get from Windows programs are in cmdline.c.  */

#include "test.h"

#ifdef __CYGWIN__
#include <process.h>
#endif

static void
die (int signal_number)
{
  signal (signal_number, SIG_DFL);
  raise (signal_number);
}

/* Send a signal to a process that is just starting the other program, which
   takes some milliseconds.  Either its handler runs, or the new program dies,
   so the signal always ends the process. */
static void
check_signals (const char *path, char *const args[])
{
  double end = now () + 3000;
  for (int i = 0; now () < end; i++)
    {
      int status, signal_number = i % 2 ? SIGKILL : SIGTERM;
      pid_t pid = fork ();
      CHECK (pid >= 0);
      if (pid == 0)
	{
	  signal (SIGTERM, die);
	  dup2 (open ("/dev/null", O_RDWR), 1);
	  execvp (path, args);
	  _exit (1);
	}
      spin_ms (rand () % 8000 / 1e3);
      CHECK (kill (pid, signal_number) == 0);
      CHECK (waitpid (pid, &status, 0) == pid);
      CHECK (WIFSIGNALED (status) && WTERMSIG (status) == signal_number);
    }
}

RARE (signal_during_exec, 30, "exec() doesn't lose signals")
{
  char *args[] = { "sleep", "5", NULL };
  check_signals ("sleep", args);
}

RARE (stop_during_exec, 30, "a program can be stopped during exec()")
{
  double end = now () + 3000;
  while (now () < end)
    {
      int status;
      pid_t pid = fork ();
      CHECK (pid >= 0);
      if (pid == 0)
	{
	  execlp ("sleep", "sleep", "0.01", NULL);
	  _exit (1);
	}
      spin_ms (rand () % 5000 / 1e3);
      CHECK (kill (pid, SIGSTOP) == 0);
      CHECK (waitpid (pid, &status, WUNTRACED) == pid);
      CHECK (WIFSTOPPED (status) && WSTOPSIG (status) == SIGSTOP);
      CHECK (kill (pid, SIGCONT) == 0);
      CHECK (succeeds (pid));
    }
}

#ifdef __CYGWIN__

RARE (signal_during_native_exec, 30, "exec() of a Windows program doesn't lose"
      " signals")
{
  char *args[] = { "ping", "-n", "6", "127.0.0.1", NULL };
  check_signals ("C:\\Windows\\System32\\ping.exe", args);
}

/* Create an executable file. */
static void
write_program (const char *name, const char *text)
{
  FILE *file = fopen (name, "w");
  CHECK (file && fputs (text, file) >= 0 && fclose (file) == 0);
  CHECK (chmod (name, 0755) == 0);
}

static bool
is_impersonated (void)
{
  HANDLE token;
  if (!OpenThreadToken (GetCurrentThread (), TOKEN_QUERY, TRUE, &token))
    {
      return false;
    }
  CloseHandle (token);
  return true;
}

FIX (keep_user, 20, "after seteuid(), a process is still that user when it has"
     " started a program")
{
  HANDLE token, restricted;
  char *args[] = { "invalid", NULL };
  CHECK (OpenProcessToken (GetCurrentProcess (), TOKEN_ALL_ACCESS, &token));
  CHECK (CreateRestrictedToken (token, DISABLE_MAX_PRIVILEGE, 0, NULL, 0, NULL,
				0, NULL, &restricted));
  /* Let seteuid() switch to this token, as sshd and su do with one of another
     user. */
  cygwin_internal (CW_SET_EXTERNAL_TOKEN, restricted, CW_TOKEN_RESTRICTED);
  CHECK (seteuid (getuid ()) == 0);
  CHECK (is_impersonated ());

  CHECK (pclose (popen ("true", "r")) == 0);
  CHECK (is_impersonated ());
  CHECK (system ("true") == 0);
  CHECK (is_impersonated ());
  CHECK (succeeds (spawnl (_P_NOWAIT, "/bin/true", "true", NULL)));
  CHECK (is_impersonated ());

  /* Windows refuses to run this. */
  char program[4096] = "MZ";
  program[0x18] = 0x40;
  program[0x3c] = 0x80;
  int fd = open ("invalid.exe", O_CREAT | O_WRONLY, 0755);
  CHECK (write (fd, program, sizeof program) == sizeof program);
  CHECK (close (fd) == 0);
  CHECK (execv ("./invalid.exe", args) == -1);
  CHECK (is_impersonated ());
}

FIX (not_in_path, 10, "spawnlp() doesn't look for a program in the current"
     " directory")
{
  const char *args[] = { "program", NULL };
  write_program ("program", "#!/bin/sh\nexit 7\n");
  CHECK (spawnl (_P_WAIT, "./program", "program", NULL) == 7 << 8);
  CHECK (spawnvp (_P_WAIT, "program", args) == -1 && errno == ENOENT);
  CHECK (spawnlp (_P_WAIT, "program", "program", NULL) == -1
	 && errno == ENOENT);
  CHECK (spawnlpe (_P_WAIT, "program", "program", NULL, environ) == -1
	 && errno == ENOENT);

  CHECK (setenv ("PATH", "/bin:.", 1) == 0);
  CHECK (spawnlp (_P_WAIT, "program", "program", NULL) == 7 << 8);
  CHECK (spawnlpe (_P_WAIT, "program", "program", NULL, environ) == 7 << 8);
}

/* Run a batch file with up to 9 arguments, and check what it prints. */
static void __attribute__ ((sentinel))
check_batch (const char *name, const char *expected, ...)
{
  char *args[11] = { (char *) name }, output[1000] = "";
  int fds[2], count = 1;
  size_t length = 0;
  ssize_t n;
  va_list ap;

  va_start (ap, expected);
  while ((args[count] = va_arg (ap, char *)))
    {
      count++;
    }
  va_end (ap);
  CHECK (pipe2 (fds, O_CLOEXEC) == 0);
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      dup2 (fds[1], 1);
      execv (name, args);
      _exit (1);
    }
  CHECK (close (fds[1]) == 0);
  while ((n = read (fds[0], output + length, sizeof output - 1 - length)) > 0)
    {
      length += n;
    }
  CHECK (close (fds[0]) == 0);
  CHECK (succeeds (pid));
  output[strcspn (output, "\r\n")] = '\0';
  if (strcmp (output, expected) != 0)
    {
      fprintf (stderr, "        %s printed: %s\n        expected: %s\n", name,
	       output, expected);
      _exit (FAILED);
    }
}

/* Create a batch file that prints its arguments. */
static void
write_batch (const char *name)
{
  char path[MAX_PATH], text[MAX_PATH + 30];
  CHECK (cygwin_conv_path (CCP_POSIX_TO_WIN_A, "/bin/printf.exe", path,
			   sizeof path) == 0);
  snprintf (text, sizeof text, "@\"%s\" \"[%%%%s]\" %%*\r\n", path);
  write_program (name, text);
}

FIX (batch_arguments, 20, "cmd.exe doesn't run a part of an argument")
{
  write_batch ("print.cmd");
  check_batch ("./print.cmd", "[a&echo>created][b|c][<][(x)][^]",
	       "a&echo>created", "b|c", "<", "(x)", "^", NULL);
  check_batch ("./print.cmd", "[say \"a & echo > created\"][\"][&echo>created]",
	       "say \"a & echo > created\"", "\"", "&echo>created", NULL);
  check_batch ("./print.cmd", "[\\\"&echo>created\\][a b\\][c]",
	       "\\\"&echo>created\\", "a b\\", "c", NULL);
  check_batch ("./print.cmd", "[%PATH%][100%][%][a b%cd%%]",
	       "%PATH%", "100%", "%", "a b%cd%%", NULL);
  /* cmd.exe ignores carriage returns. */
  check_batch ("./print.cmd", "[a\\][\\\" b][]", "a\\\r", "\\\r\" b\r", "\r",
	       NULL);
  CHECK (access ("created", F_OK) == -1);

  CHECK (spawnl (_P_WAIT, "./print.cmd", "print.cmd", "a\nb", NULL) == -1);
  CHECK (errno == EINVAL);
}

FIX (batch_name, 10, "cmd.exe doesn't run a part of a batch file's name")
{
  CHECK (mkdir ("a b", 0755) == 0);
  write_batch ("a b/print.bat");
  check_batch ("a b/print.bat", "[a][b c][d&e]", "a", "b c", "d&e", NULL);
  CHECK (mkdir ("a&b %PATH%^(c)", 0755) == 0);
  write_batch ("a&b %PATH%^(c)/print.bat");
  check_batch ("a&b %PATH%^(c)/print.bat", "[a][b c]", "a", "b c", NULL);
  CHECK (mkdir ("a&b", 0755) == 0);
  write_batch ("a&b/print.bat");
  check_batch ("a&b/print.bat", "[a][b c]", "a", "b c", NULL);
}

TEST (batch_options, 10, "batch files get harmless arguments without quotes")
{
  write_program ("echo.bat", "@echo {%1}{%2}{%3}{%4}\r\n");
  /* To cmd.exe, "=" separates arguments.  vcvarsall.bat, for example, needs
     that for its options. */
  check_batch ("./echo.bat", "{--a}{b}{/c:\\d}{}", "--a=b", "/c:\\d", NULL);
  check_batch ("./echo.bat", "{\"a b\"}{@x#y}{C:\\a\\}{\"\"}", "a b", "@x#y",
	       "C:\\a\\", "", NULL);
}

#endif
