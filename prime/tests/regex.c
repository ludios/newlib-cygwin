/* regex.c: regcomp() and regexec() */

#include "test.h"
#include <locale.h>
#include <regex.h>

enum { BASIC = 0, EXTENDED = REG_EXTENDED, ICASE = REG_EXTENDED | REG_ICASE };

static const char *locale = "en_US.UTF-8";

/* Search the text for the regex, and return whether the result is the expected
   one: where the match and each group begin and end, in bytes, e.g. "0-3 0-1",
   or "" if nothing matches. */
static bool
finds (const char *regex, int flags, const char *text, const char *expected)
{
  regex_t compiled;
  regmatch_t match[10];
  char found[200] = "", *end = found;
  if (!setlocale (LC_ALL, locale))
    {
      SKIP ("a locale doesn't exist");
    }
  CHECK (regcomp (&compiled, regex, flags) == 0);
  if (regexec (&compiled, text, 10, match, 0) == 0)
    {
      for (size_t i = 0; i <= compiled.re_nsub; i++)
	{
	  end += sprintf (end, "%s%d-%d", i ? " " : "", (int) match[i].rm_so,
			  (int) match[i].rm_eo);
	}
    }
  regfree (&compiled);
  if (strcmp (found, expected) != 0)
    {
      fprintf (stderr, "        /%s/ in \"%s\": \"%s\", not \"%s\"\n", regex,
	       text, found, expected);
      return false;
    }
  return true;
}

/*** Brackets ***/

FIX (brackets, 5, "brackets with one ASCII character keep the other ones")
{
  CHECK (finds ("[éa]", EXTENDED, "é", "0-2"));
  CHECK (finds ("[éa]", EXTENDED, "a", "0-1"));
  CHECK (finds ("[а-я ]+", EXTENDED, "привет мир", "0-19"));
  CHECK (finds ("[[:alpha:].]+", EXTENDED, "é.a", "0-4"));
  CHECK (finds ("[é]", EXTENDED, "é", "0-2"));
}

FIX (brackets_inverted, 5, "[^é] and [^\\x01-\\x7f] match all but these")
{
  CHECK (finds ("[^é]", EXTENDED, "é", ""));
  CHECK (finds ("[^é]", EXTENDED, "éx", "2-3"));
  locale = "C.UTF-8";
  CHECK (finds ("[^\x01-\x7f]", EXTENDED, "abcé", "3-5"));
}

FIX (dotless_i, 5, "REG_ICASE works with letters whose other case is ASCII")
{
  /* This used to free memory twice, which didn't crash each time. */
  for (int i = 0; i < 20; i++)
    {
      CHECK (finds ("ışık", ICASE, "ışık", "0-7"));
    }
}

/*** Single characters ***/

FIX (non_ascii, 5, "a basic regex can contain any letter")
{
  CHECK (finds ("č", BASIC, "č", "0-2"));
  CHECK (finds ("Привет", BASIC, "Привет", "0-12"));
  CHECK (finds ("\\č", BASIC, "č", "0-2"));
  CHECK (finds ("\\П\\č", EXTENDED, "Пč", "0-4"));
  for (wchar_t c = 0x80; c < 0xd800; c++)
    {
      char letter[MB_LEN_MAX + 1] = "";
      regex_t compiled;
      CHECK (wctomb (letter, c) > 0);
      CHECK (regcomp (&compiled, letter, BASIC) == 0);
      regfree (&compiled);
    }
}

FIX (optional, 5, "\\? at the beginning is part of the match")
{
  CHECK (finds ("-\\?[0-9]\\+", BASIC, "x = -5", "4-6"));
  CHECK (finds ("a\\?b", BASIC, "ab", "0-2"));
  CHECK (finds ("a\\?b", BASIC, "b", "0-1"));
}

FIX (word_characters, 5, "the underscore matches \\w")
{
  CHECK (finds ("\\w+", EXTENDED, "foo_bar", "0-7"));
  CHECK (finds ("\\w*", BASIC, "foo_bar", "0-7"));
  CHECK (finds ("\\W", EXTENDED, "foo_bar", ""));
  CHECK (finds ("\\w+", ICASE, " é_É ", "1-6"));
}

FIX (word_end, 5, "\\> and \\b work after a non-ASCII letter")
{
  CHECK (finds ("(.+)\\>", EXTENDED, "café", "0-5 0-5"));
  CHECK (finds ("\\<(\\w+)\\>", EXTENDED, "olé olé", "0-4 0-4"));
  CHECK (finds ("\\(.*\\)\\>", BASIC, "Übergrößé", "0-13 0-13"));
  CHECK (finds ("\\>[,.]", EXTENDED, "olé, x", "4-5"));
  CHECK (finds ("\\B[bc]", EXTENDED, "éb", "2-3"));
  CHECK (finds ("(.+)\\>", EXTENDED, "\xe9 a", "1-3 1-3"));
}

FIX (words, 5, "\\<, \\> and \\b work with letters of all languages")
{
  CHECK (finds ("\\<мир\\>", EXTENDED, "привет мир", "13-19"));
  CHECK (finds ("\\<\\w+\\>", EXTENDED, "  привет  ", "2-14"));
  CHECK (finds ("\\w+\\b", EXTENDED, "日本語 x", "0-9"));
  CHECK (finds ("мир\\B", EXTENDED, "мир мира", "7-13"));
  CHECK (finds ("(a)\\1é\\>", EXTENDED, "aaé", "0-4 0-1"));
  CHECK (finds ("(é)\\1\\>", EXTENDED, "éé x", "0-4 0-2"));
  CHECK (finds ("(.)\\1\\b", EXTENDED, "жжж", "2-6 2-4"));
  CHECK (finds ("\\<(.)\\1", EXTENDED, "жаа аа", "7-11 7-9"));
}

/*** Back references ***/

FIX (nested_repetitions, 5, "a * in a * ends, also with \\1")
{
  CHECK (finds ("((a)*)*\\2", EXTENDED, "ba", ""));
  CHECK (finds ("^(([a-z]+)*,*)*;\\2$", EXTENDED, "foo,bar;baz", ""));
  CHECK (finds ("^(([a-z]+)*,)*;\\2$", EXTENDED, "foo,bar,;bar",
		"0-12 4-8 4-7"));
  CHECK (finds ("\\(\\(a\\)*\\)*\\2", BASIC, "ba", ""));
}

FIX (behind_end, 5, "a failed \\1 doesn't search behind the end of the text")
{
  CHECK (finds ("((a*)b)*\\2", EXTENDED, "c\0xxab", ""));
  CHECK (finds ("(([a-z]*),)*\\2$", EXTENDED, "foo\0bar,baz,", ""));
}

FIX (alternatives, 5, "alternatives and ? work together with \\1")
{
  CHECK (finds ("(a|b)c\\1", EXTENDED, "aca", "0-3 0-1"));
  CHECK (finds ("^(['\"]?)foo\\1$", EXTENDED, "'foo'", "0-5 0-1"));
  CHECK (finds ("^(['\"]?)foo\\1$", EXTENDED, "foo", "0-3 0-0"));
  CHECK (finds ("<(b|i)>.*</\\1>", EXTENDED, "<i><b>x</b>", "3-11 4-5"));
  CHECK (finds ("\\(.\\)x\\{0,1\\}\\1", BASIC, "axa", "0-3 0-1"));
  CHECK (finds ("^(-*)(foo|bar)\\1$", EXTENDED, "--foo", ""));
  CHECK (finds ("(.?)\\1", EXTENDED, "aa", "0-2 0-1"));
}

TEST (many_ways, 10, "a regex that can match a text in many ways takes < 10 s")
{
  regex_t regex;
  char text[200] = "";
  for (int i = 0; i < 40; i++)
    {
      strcat (text, "ab");
    }
  strcat (text, "-");
  for (int i = 0; i < 40; i++)
    {
      strcat (text, "ba");
    }
  strcat (text, "x");
  CHECK (regcomp (&regex, "^((a|b|ab)+)-\\1x$", EXTENDED) == 0);
  int error = regexec (&regex, text, 0, NULL, 0);
  CHECK (error == REG_NOMATCH || error == REG_ESPACE);
}

FIX (long_text, 10, "a long text doesn't need more stack than there is")
{
  enum { LENGTH = 15000 };
  static char text[LENGTH + 3];
  regex_t regex;
  regmatch_t match[3];
  memset (text, 'a', LENGTH);
  strcpy (text + LENGTH, ";a");
  CHECK (regcomp (&regex, "^((a|b)*);\\2$", EXTENDED) == 0);
  int error = regexec (&regex, text, 3, match, 0);
  CHECK (error == REG_ESPACE || (error == 0 && match[1].rm_eo == LENGTH));
  /* The stack is enough for this one. */
  memset (text, 'a', 1000);
  strcpy (text + 1000, ";a");
  CHECK (regexec (&regex, text, 3, match, 0) == 0);
  CHECK (match[1].rm_eo == 1000 && match[2].rm_so == 999);
}
