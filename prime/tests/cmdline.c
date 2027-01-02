/* cmdline.c: the arguments that programs get from Windows programs

   A Windows program passes only a command line, and Cygwin has to find the
   arguments in it.  Most programs write it for Microsoft's C library, but
   people also type commands in cmd.exe, where wildcards should work.  */

#include "test.h"

#ifdef __CYGWIN__
#include <io.h>

static char output[40000];

/* Start printf as a Windows program does it, with "NAME [%s] ARGUMENTS", and
   check what it prints. */
static void
check_line (const char *name, const char *arguments, const char *expected)
{
  static char line[40000];
  static WCHAR wide_line[40000];
  WCHAR path[MAX_PATH];
  STARTUPINFOW info = { .cb = sizeof info, .dwFlags = STARTF_USESTDHANDLES };
  PROCESS_INFORMATION process;
  DWORD status;
  int file = open ("output", O_RDWR | O_CREAT | O_TRUNC, 0600);

  CHECK (file >= 0);
  info.hStdOutput = info.hStdError = (HANDLE) get_osfhandle (file);
  CHECK (cygwin_conv_path (CCP_POSIX_TO_WIN_W, "/bin/printf.exe", path,
			   sizeof path) == 0);
  snprintf (line, sizeof line, "%s \"[%%s]\" %s", name, arguments);
  CHECK (MultiByteToWideChar (CP_UTF8, 0, line, -1, wide_line, 40000) > 0);
  CHECK (CreateProcessW (path, wide_line, NULL, NULL, TRUE, 0, NULL, NULL,
			 &info, &process));
  CHECK (WaitForSingleObject (process.hProcess, 10000) == WAIT_OBJECT_0);
  CHECK (GetExitCodeProcess (process.hProcess, &status));
  CloseHandle (process.hProcess);
  CloseHandle (process.hThread);
  ssize_t length = pread (file, output, sizeof output - 1, 0);
  CHECK (length >= 0 && close (file) == 0);
  output[length] = '\0';
  if (status != 0 || strcmp (output, expected) != 0)
    {
      fprintf (stderr, "        %s\n        became:   %s\n"
	       "        expected: %s\n", line, output, expected);
      _exit (FAILED);
    }
}

static void
check (const char *arguments, const char *expected)
{
  check_line ("printf", arguments, expected);
}

TEST (simple, 10, "arguments can be between double quotes")
{
  check ("a  \"b c\" \t d\"e f\"g", "[a][b c][de fg]");
  check ("\"\" a", "[][a]");
  check ("\"a \"\"b\"\" c\" d", "[a \"b\" c][d]");
  check ("\"a \\\"b\\\" c\" C:\\d \"C:\\e f\\g\"",
	 "[a \"b\" c][C:\\d][C:\\e f\\g]");
  check ("\"\xc3\xa4 \xe2\x82\xac\" b", "[\xc3\xa4 \xe2\x82\xac][b]");
  check_line ("\"C:\\a b\\printf\"", "a", "[a]");
}

/* Python, for example, only puts quotes around arguments with spaces. */
FIX (escaped_quotes, 10, "\\\" is a double quote, also outside of quotes")
{
  check ("-d {\\\"a\\\":1,\\\"b*\\\":2} url", "[-d][{\"a\":1,\"b*\":2}][url]");
  check ("a\\\\\\\"b c\\\\\"d e\" f", "[a\\\"b][c\\d e][f]");
  check ("\\\"it's\\\" don't", "[\"it's\"][don't]");
  check ("\"C:/a.exe \\\"b c\\\"\" d", "[C:/a.exe \"b c\"][d]");
}

FIX (backslashes, 10, "other backslashes are ordinary characters")
{
  check ("\"a\\\\b c\" a\\\\b", "[a\\\\b c][a\\\\b]");
  check ("\"\\\\127.0.0.1\\a b\" a\\b(1).exe",
	 "[\\\\127.0.0.1\\a b][a\\b(1).exe]");
  check ("\\\\127.0.0.1\\a\\*.c", "[\\\\127.0.0.1\\a\\*.c]");
  check ("C:\\1\\2\\3\\4\\5\\6\\7\\8\\9\\10\\11\\12\\13\\14\\15\\16\\17\\*",
	 "[C:\\1\\2\\3\\4\\5\\6\\7\\8\\9\\10\\11\\12\\13\\14\\15\\16\\17\\*]");
}

FIX (newline, 10, "a newline doesn't end an argument")
{
  check ("a\nb c", "[a\nb][c]");
}

FIX (long_argument, 20, "an argument can have more than 8 KB")
{
  static char line[32000], expected[32000];
  for (int length = 8000; length < 31000; length += 5000)
    {
      sprintf (line, "\"%0*d\" b", length, 0);
      sprintf (expected, "[%0*d][b]", length, 0);
      check (line, expected);
    }
}

FIX (apostrophe, 10, "the name of the program can have an apostrophe")
{
  check_line ("C:\\O'Brien\\printf", "a b", "[a][b]");
  check ("O'Brien b", "[O'Brien][b]");
}

/* Return a random number below n. */
static int
below (int n)
{
  return rand () % n;
}

FIX (random, 10, "the arguments are what a program has quoted like Python")
{
  static const char characters[] = "ab\\\\\" \t\n:/=,.&";
  static char line[4000], expected[4000];
  char *l = line, *e = expected;

  for (int i = 0; i < 300; i++)
    {
      char argument[9] = "";
      int length = below (sizeof argument), backslashes = 0;
      for (int j = 0; j < length; j++)
	{
	  argument[j] = characters[below (sizeof characters - 1)];
	}
      const char *quote = !*argument || strpbrk (argument, " \t") ? "\"" : "";
      l += sprintf (l, " %s", quote);
      for (int j = 0; j < length; j++)
	{
	  if (argument[j] == '"')
	    {
	      l += sprintf (l, "%.*s", backslashes + 1, "\\\\\\\\\\\\\\\\\\");
	    }
	  backslashes = argument[j] == '\\' ? backslashes + 1 : 0;
	  *l++ = argument[j];
	}
      l += sprintf (l, "%.*s%s", *quote ? backslashes : 0, "\\\\\\\\\\\\\\\\",
		    quote);
      e += sprintf (e, "[%s]", argument);
    }
  check (line, expected);
}

static void
write_file (const char *name, const char *text)
{
  FILE *file = fopen (name, "w");
  CHECK (file && fputs (text, file) >= 0 && fclose (file) == 0);
}

TEST (typed, 20, "people can use wildcards, single quotes and @file")
{
  write_file ("a1", "");
  write_file ("a2", "");
  check ("a* a? \"a\"[12]", "[a1][a2][a1][a2][a1][a2]");
  check ("\"a*\" 'a*' a\\* b*", "[a*][a*][a*][b*]");
  check ("{b,c}d", "[bd][cd]");
  check ("'a b' -x'\"c\" d'", "[a b][-x\"c\" d]");
  check ("\\( -name \"\\(\" \\)", "[(][-name][\\(][)]");

  write_file ("list", "a1\nb \"c d\"\n'e f'\n\na*\n");
  check ("x @list \"@list\" y", "[x][a1][b][c d][e f][a1][a2][@list][y]");
  write_file ("lists", "@list\n@none\n");
  check ("@lists z", "[a1][b][c d][e f][a1][a2][@none][z]");
}

FIX (at_names, 10, "many arguments can begin with @")
{
  check ("@1 @2 @3 @4 @5 @6 @7 @8 @9 @10 @11",
	 "[@1][@2][@3][@4][@5][@6][@7][@8][@9][@10][@11]");
}

FIX (noglob, 10, "CYGWIN=noglob only turns off what is for people")
{
  CHECK (SetEnvironmentVariableA ("CYGWIN", "noglob"));
  write_file ("a1", "");
  check ("a* 'a {b,c} ~", "[a*]['a][{b,c}][~]");
  check ("\"say \\\"hello\\\" now\" \"a \"\"b\"\"\"",
	 "[say \"hello\" now][a \"b\"]");
  check ("{\\\"a\\\":1} \"a b\\\\\" \"C:\\a b\"",
	 "[{\"a\":1}][a b\\][C:\\a b]");
}

/* strace is a Windows program, and sets CYGWIN=noglob.  It writes a double
   quote as two, but doesn't double the backslashes before it. */
FIX (strace, 30, "a program gets the same arguments with strace")
{
  if (access ("/bin/strace.exe", X_OK) != 0)
    {
      SKIP ("There is no strace.");
    }
  write_file ("list", "a b");
  char line[1000];
  FILE *program = popen ("strace -o log printf '[%s]' '{\"a\": \"b  c\"}'"
			 " a\\\"b 'a \\\"b\\\"' 'a b\\' '' @list 'a*'", "r");
  CHECK (program && fgets (line, sizeof line, program));
  CHECK (pclose (program) == 0);
  CHECK (strcmp (line, "[{\"a\": \"b  c\"}][a\"b][a \\\"b\\\"][a b\\][][@list]"
		 "[a*]") == 0);
}

#endif
