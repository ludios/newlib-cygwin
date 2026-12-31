/* wordexp.c: wordexp(), which lets a shell expand words */

#include "test.h"
#include <spawn.h>
#include <wordexp.h>

#define COUNT_OF(array) (sizeof (array) / sizeof *(array))

struct words
{
  const char *words;
  const char *expected;	/* Each expanded word, followed by a | */
};

/* Check the result of wordexp(), and end the test if it's wrong. */
static void
check_words (const char *words, int flags, int expected_error,
	     const char *expected)
{
  char actual[1000] = "";
  wordexp_t w = { 0 };

  int error = wordexp (words, &w, flags);
  if (error == 0)
    {
      for (size_t i = 0; i < w.we_wordc; i++)
	{
	  strcat (strcat (actual, w.we_wordv[i]), "|");
	}
      CHECK (w.we_wordv[w.we_wordc] == NULL);
      wordfree (&w);
    }
  if (error != expected_error || strcmp (actual, expected) != 0)
    {
      fprintf (stderr, "        wordexp (<%s>) returned %d, <%s>, not %d, "
	       "<%s>\n", words, error, actual, expected_error, expected);
      _exit (FAILED);
    }
}

static void
check_all (const struct words *cases, size_t count, int flags)
{
  for (size_t i = 0; i < count; i++)
    {
      check_words (cases[i].words, flags, 0, cases[i].expected);
    }
}

static bool
exists (const char *name)
{
  return access (name, F_OK) == 0;
}

static void
create_file (const char *name)
{
  CHECK (close (creat (name, 0600)) == 0);
}

TEST (expansions, 60, "wordexp() expands words like a shell")
{
  static const struct words cases[] = {
    { "a  b\tc ", "a|b|c|" },
    { "'a  b' \"c  d\" e\\ f ''", "a  b|c  d|e f||" },
    { "$V \"$V\" '$V' \\$V ${V}c", "a|b|a b|$V|$V|a|bc|" },
    { "${V#a} ${#V} ${UNSET:-c d} \"${UNSET:-c d}\"", "b|3|c|d|c d|" },
    { "~ ~/a '~' a~", "/home|/home/a|~|a~|" },
    { "*.c '*.c' \"*.c\" ?.h *.none", "1.c|2.c|*.c|*.c|3.h|*.none|" },
    { "$((1 + 2 * 3)) $(((1 + 2) * 3))", "7|9|" },
    { "$(echo a b) \"$(echo a b)\" `echo c`", "a|b|a b|c|" },
    { "$(echo \")\" '`' $(echo a)) \"$(echo \"a  b\")\"", ")|`|a|a  b|" },
  };
  setenv ("V", "a b", 1);
  setenv ("HOME", "/home", 1);
  create_file ("1.c");
  create_file ("2.c");
  create_file ("3.h");
  check_all (cases, COUNT_OF (cases), 0);
}

FIX (plain_words, 60, "-a, if, ! and #a are words like all others")
{
  static const struct words cases[] = {
    { "-O2 -Wall", "-O2|-Wall|" }, { "--version", "--version|" },
    { "+x", "+x|" }, { "-- a", "--|a|" }, { "time a", "time|a|" },
    { "if a", "if|a|" }, { "! a", "!|a|" }, { "V=a b", "V=a|b|" },
    { "-bg #ffffff a", "-bg|#ffffff|a|" }, { "#a b#c", "#a|b#c|" },
  };
  check_all (cases, COUNT_OF (cases), 0);
}

FIX (no_words, 60, "words can expand to nothing")
{
  static const struct words cases[] = {
    { "", "" }, { " \t", "" }, { "$UNSET", "" }, { "$(true) $UNSET", "" },
    { "\"$UNSET\"", "|" },
  };
  check_all (cases, COUNT_OF (cases), 0);
}

FIX (newlines, 60, "a word can contain newlines")
{
  static const struct words cases[] = {
    { "'a\nb' c", "a\nb|c|" }, { "\"$V\" c", "\na\n\nb\n|c|" },
    { "$V c", "a|b|c|" }, { "\"$(echo a; echo b)\" c", "a\nb|c|" },
  };
  setenv ("V", "\na\n\nb\n", 1);
  check_all (cases, COUNT_OF (cases), 0);
}

FIX (many_words, 20, "the words can be larger than the buffer of a pipe")
{
  enum { COUNT = 15000 };
  static char value[2 * COUNT + 1];
  wordexp_t w;
  for (int i = 0; i < COUNT; i++)
    {
      memcpy (value + 2 * i, "a ", 2);
    }
  setenv ("V", value, 1);
  CHECK (wordexp ("$V $V $V \"$V$V$V\"", &w, 0) == 0);
  CHECK (w.we_wordc == 3 * COUNT + 1);
  CHECK (strcmp (w.we_wordv[3 * COUNT - 1], "a") == 0);
  CHECK (strlen (w.we_wordv[3 * COUNT]) == 6 * COUNT);
  wordfree (&w);
}

FIX (bad_characters, 60, "wordexp() rejects special characters of the shell")
{
  char words[20], expected[20];
  for (const char *bad = "\n|&;<>(){}"; *bad; bad++)
    {
      sprintf (words, "a%cb", *bad);
      check_words (words, 0, WRDE_BADCHAR, "");
      sprintf (words, "'a%cb' \"a%cb\"", *bad, *bad);
      sprintf (expected, "a%cb|a%cb|", *bad, *bad);
      check_words (words, 0, 0, expected);
    }
  check_words ("a $(echo b) >file", 0, WRDE_BADCHAR, "");
  CHECK (!exists ("file"));
}

FIX (syntax_errors, 60, "wordexp() recognizes syntax errors")
{
  static const char *const cases[] = {
    "a 'b", "a \"b", "$(echo a", "`echo a", "${V", "\"$(echo a\"", "a\\" };
  for (size_t i = 0; i < COUNT_OF (cases); i++)
    {
      check_words (cases[i], 0, WRDE_SYNTAX, "");
    }
}

/* Without WRDE_NOCMD, each of these creates the file "ran", at least with one of
   the values of V. */
FIX (no_commands, 60, "with WRDE_NOCMD, wordexp() runs no command")
{
  static const char *const commands[] = {
    "$(>ran)", "`>ran`", "a\"b$(>ran)\"", "\"`>ran`\"", "'a'$(>ran)",
    "${UNSET:-$(>ran)}", "${UNSET:-${UNSET:-$(>ran)}}", "$(($(>ran) 1))",
    "$((`>ran` 1))",
  };
  /* glibc doesn't run them either, but its result is another one for some. */
  static const char *const tricks[] = {
    "$((V))", "$(($V))", "$((1 + a[$(>ran)]))", "$[$(>ran)]", "$((>ran) )",
    "\"${UNSET:-`>ran`}\"", "\"${UNSET:-'}$(>ran)'}\"", "${V@P}", "${!V}",
    "${#V[$(>ran)]}", "${V:V}", "${V:$(>ran)}", "${V/$(>ran)/}",
    "${UNSET:-<(>ran)}", "\"$$(\"'$(>ran)'\")\"",
    "\"$\\\n(>ran)\"", "\"$\r(>ran)\"",
    "\"${LC_ALL:=ja_JP.SJIS}\203\\$(>ran)\"",
  };
  wordexp_t w;

  unsetenv ("LC_ALL");
  unsetenv ("LC_CTYPE");
  setenv ("LANG", "C.UTF-8", 1);
  setenv ("SHELLOPTS", "igncr", 1);
  for (int i = 0; i < 2; i++)
    {
      setenv ("V", i ? "$(>ran)" : "a[$(>ran)]", 1);
      for (size_t j = 0; j < COUNT_OF (commands); j++)
	{
	  check_words (commands[j], WRDE_NOCMD, WRDE_CMDSUB, "");
	  CHECK (!exists ("ran"));
	}
      for (size_t j = 0; j < COUNT_OF (tricks); j++)
	{
	  if (wordexp (tricks[j], &w, WRDE_NOCMD) == 0)
	    {
	      wordfree (&w);
	    }
	  if (exists ("ran"))
	    {
	      fprintf (stderr, "        %s ran a command\n", tricks[j]);
	      _exit (FAILED);
	    }
	}
    }
#ifdef __CYGWIN__
  /* Not all shells know that the \ belongs to the character before it. */
  setenv ("LC_ALL", "ja_JP.SJIS", 1);
  check_words ("\203\\ $V", WRDE_NOCMD, WRDE_CMDSUB, "");
#endif
}

TEST (other_expansions, 60, "WRDE_NOCMD only forbids commands")
{
  static const struct words cases[] = {
    { "a '$(b)' \\$c \"\\$d\"", "a|$(b)|$c|$d|" },
    { "$V ${V} ${#V} \"$V\"", "$(a)|$(a)|4|$(a)|" },
    { "${UNSET:-a b} \"${UNSET-a b}\" ${V:+c} ${V#?}", "a|b|a b|c|(a)|" },
    { "$((1 + 2 * (3 - 4))) *.c", "-1|1.c|" },
  };
  setenv ("V", "$(a)", 1);
  create_file ("1.c");
  check_all (cases, COUNT_OF (cases), WRDE_NOCMD);
}

#ifdef __CYGWIN__
TEST (charsets, 60, "wordexp() knows characters that contain a \\")
{
  setenv ("LC_ALL", "ja_JP.SJIS", 1);
  check_words ("\203\\ a\203\\'b'", 0, 0, "\203\\|a\203\\b|");
  check_words ("\203\\ a", WRDE_NOCMD, 0, "\203\\|a|");
}
#endif

FIX (undefined, 60, "with WRDE_UNDEF, variables must be defined")
{
  setenv ("V", "a", 1);
  setenv ("EMPTY", "", 1);
  check_words ("$V$EMPTY b", WRDE_UNDEF, 0, "a|b|");
  check_words ("a $UNSET", WRDE_UNDEF, WRDE_BADVAL, "");
  check_words ("a \"${UNSET}\"", WRDE_UNDEF, WRDE_BADVAL, "");
  check_words ("$V 'a", WRDE_UNDEF, WRDE_SYNTAX, "");
}

/* Return how much wordexp() prints to stderr. */
static int
error_output (const char *words, int flags, const char *expected)
{
  struct stat st;
  int copy = dup (2), fd = creat ("errors", 0600);
  CHECK (copy >= 0 && dup2 (fd, 2) == 2);
  check_words (words, flags, 0, expected);
  CHECK (dup2 (copy, 2) == 2 && fstat (fd, &st) == 0);
  close (copy);
  close (fd);
  return st.st_size;
}

FIX (warnings, 60, "what a command prints to stderr isn't an error")
{
  CHECK (error_output ("$(echo a; echo b >&2) c", 0, "a|c|") == 0);
  CHECK (error_output ("$(echo a; echo b >&2) c", WRDE_SHOWERR, "a|c|") == 2);
}

TEST (several_calls, 60, "wordexp() can add words, and reserve space")
{
  wordexp_t w = { .we_offs = 2 };
  CHECK (wordexp ("a b", &w, WRDE_DOOFFS) == 0);
  CHECK (w.we_wordc == 2 && !w.we_wordv[0] && !w.we_wordv[1]);
  CHECK (wordexp ("c", &w, WRDE_DOOFFS | WRDE_APPEND) == 0);
  CHECK (w.we_wordc == 3 && !w.we_wordv[0] && !w.we_wordv[1]);
  CHECK (strcmp (w.we_wordv[2], "a") == 0 && strcmp (w.we_wordv[3], "b") == 0);
  CHECK (strcmp (w.we_wordv[4], "c") == 0 && !w.we_wordv[5]);
  CHECK (wordexp ("d", &w, WRDE_REUSE) == 0);
  CHECK (w.we_wordc == 1 && strcmp (w.we_wordv[0], "d") == 0 && !w.we_wordv[1]);
  wordfree (&w);
}

FIX (errors_change_nothing, 60, "an error of wordexp() keeps earlier words")
{
  static const struct
  {
    const char *words;
    int error;
  } cases[] = {
    { "'c", WRDE_SYNTAX }, { "c|d", WRDE_BADCHAR }, { "$(c)", WRDE_CMDSUB } };
  static const int flags[] = { 0, WRDE_APPEND, WRDE_DOOFFS };
  wordexp_t w = { 0 };

  CHECK (wordexp ("a b", &w, 0) == 0);
  char **words = w.we_wordv;
  for (size_t i = 0; i < COUNT_OF (cases) * COUNT_OF (flags); i++)
    {
      w.we_offs = 0;
      CHECK (wordexp (cases[i / 3].words, &w, WRDE_NOCMD | flags[i % 3])
	     == cases[i / 3].error);
      CHECK (w.we_wordc == 2 && w.we_wordv == words);
      CHECK (strcmp (words[0], "a") == 0 && strcmp (words[1], "b") == 0);
    }
  wordfree (&w);
}

FIX (signal_handlers, 20, "signal handlers run while wordexp() waits")
{
  static const int flags[] = { SA_RESTART, 0 };
  for (int i = 0; i < 2; i++)
    {
      signals = 0;
      set_alarm (count_signal, flags[i], 10, 10);
      check_words ("$(sleep 0.5; echo a)", 0, 0, "a|");
      stop_alarm ();
      CHECK (signals > 15);
      CHECK (waitpid (-1, NULL, WNOHANG) == -1 && errno == ECHILD);
    }
}

TEST (nested_deeply, 60, "deeply nested substitutions don't overflow the stack")
{
  static const char *const begins[] = { "${a:-", "\"${a:-", "$(", "$((" };
  static char words[500000];
  wordexp_t expansion;
  check_words ("${a:-${a:-${a:-${a:-${a:-b}}}}}", 0, 0, "b|");
  for (size_t i = 0; i < sizeof begins / sizeof *begins; i++)
    {
      words[0] = '\0';
      for (char *p = words; p < words + sizeof words - 10;)
	{
	  p = stpcpy (p, begins[i]);
	}
      CHECK (wordexp (words, &expansion, WRDE_NOCMD) != 0);
      CHECK (wordexp (words, &expansion, 0) != 0);
    }
}

static void *
start_sleepers (void *unused UNUSED)
{
  char *args[] = { "sleep", "20", NULL };
  for (int i = 0; i < 20; i++)
    {
      pid_t pid;
      CHECK (posix_spawnp (&pid, "sleep", NULL, NULL, args, environ) == 0);
    }
  return NULL;
}

/* If one of them inherited the pipe, wordexp() would wait for it, too. */
RARE (other_programs, 60, "wordexp() only waits for its own shell")
{
  pthread_t thread = start_thread (start_sleepers, NULL);
  double begin = now ();
  do
    {
      check_words ("$(echo a)", 0, 0, "a|");
    }
  while (!ends (thread, 1));
  CHECK (now () - begin < 15000);
}
