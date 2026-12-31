/* argz.c: tests of argz.h and envz.h, i.e. of vectors such as "a\0bc\0"

   test.h describes how to run them. */

#include "test.h"
#include <argz.h>
#include <envz.h>
#include <sys/resource.h>

/* A vector that a test can change */
struct vector
{
  char *argz;
  size_t length;
};

/* Return a vector.  In contents, each '|' stands for a NUL, and there is
   another one at the end. */
static struct vector
vector (const char *contents)
{
  struct vector v = { strdup (contents), strlen (contents) + 1 };
  CHECK (v.argz);
  for (size_t i = 0; i < v.length; i++)
    {
      if (v.argz[i] == '|')
	{
	  v.argz[i] = '\0';
	}
    }
  return v;
}

/* Return whether v is what vector (contents) returns. */
static bool
is (struct vector v, const char *contents)
{
  struct vector other = vector (contents);
  bool same = v.length == other.length
	      && memcmp (v.argz, other.argz, v.length) == 0;
  free (other.argz);
  return same;
}

static bool
same (const char *a, const char *b)
{
  return a && b ? strcmp (a, b) == 0 : a == b;
}

/* Look up a name in vector (contents), and check that envz_entry() returns
   entry, and envz_get() value.  Either can be NULL. */
static bool
finds (const char *contents, const char *name, const char *entry,
       const char *value)
{
  struct vector v = vector (contents);
  bool found = same (envz_entry (v.argz, v.length, name), entry)
	       && same (envz_get (v.argz, v.length, name), value);
  free (v.argz);
  return found;
}

FIX (envz_lookup, 5, "envz_entry() and envz_get() only find whole names")
{
  CHECK (finds ("A=1|B=2", "B", "B=2", "2"));
  CHECK (finds ("A=1|B=2", "C", NULL, NULL));
  CHECK (finds ("USERNAME=joe|NAME=x", "NAME", "NAME=x", "x"));
  CHECK (finds ("MANPATH=/man|PATH=/bin", "PATH", "PATH=/bin", "/bin"));
  CHECK (finds ("SHOW=PATH|PATH=/bin", "PATH", "PATH=/bin", "/bin"));
  CHECK (finds ("OPTS=--color=auto", "color", NULL, NULL));
  CHECK (finds ("SHELL=bash", "bash", NULL, NULL));
  CHECK (finds ("SHELL=bash", "SHE", NULL, NULL));
  CHECK (finds ("A=1", "", NULL, NULL));
  CHECK (finds ("A=1|=x", "", "=x", "x"));
  CHECK (finds ("|A=1", "", "", NULL));
  CHECK (finds ("AB|A|A=1", "A", "A", NULL));
  CHECK (finds ("A=1|B=2", "B=3", "B=2", "2"));
  CHECK (envz_entry (NULL, 0, "A") == NULL);
}

FIX (envz_change, 5, "envz_add() and envz_merge() only replace the same name")
{
  struct vector v = { NULL, 0 }, w = vector ("NAME=y|OTHER|LAST=z");
  CHECK (envz_add (&v.argz, &v.length, "USERNAME", "joe") == 0);
  CHECK (envz_add (&v.argz, &v.length, "NAME", "x") == 0);
  CHECK (is (v, "USERNAME=joe|NAME=x"));
  CHECK (envz_add (&v.argz, &v.length, "NAME", NULL) == 0);
  CHECK (is (v, "USERNAME=joe|NAME"));
  CHECK (envz_merge (&v.argz, &v.length, w.argz, w.length, 0) == 0);
  CHECK (is (v, "USERNAME=joe|NAME|OTHER|LAST=z"));
  CHECK (envz_merge (&v.argz, &v.length, w.argz, w.length, 1) == 0);
  CHECK (is (v, "USERNAME=joe|NAME=y|OTHER|LAST=z"));
  envz_remove (&v.argz, &v.length, "NAME");
  CHECK (is (v, "USERNAME=joe|OTHER|LAST=z"));
  envz_remove (&v.argz, &v.length, "LAST");
  envz_remove (&v.argz, &v.length, "NONE");
  CHECK (is (v, "USERNAME=joe|OTHER"));
}

FIX (envz_strip, 5, "envz_strip() removes all entries that have no value")
{
  struct vector v = vector ("A=1|B|C|D=2|E");
  envz_strip (&v.argz, &v.length);
  CHECK (is (v, "A=1|D=2"));
  v = vector ("|A|B|A=");
  envz_strip (&v.argz, &v.length);
  CHECK (is (v, "A="));
  v = vector ("A|B");
  envz_strip (&v.argz, &v.length);
  CHECK (v.length == 0);
  CHECK (envz_add (&v.argz, &v.length, "C", "3") == 0);
  CHECK (is (v, "C=3"));
}

FIX (extract_empty, 5, "argz_extract() returns an empty first string, too")
{
  char *strings[4] = { invalid, invalid, invalid, invalid };
  struct vector v = vector ("|a|b");
  argz_extract (v.argz, v.length, strings);
  CHECK (strings[0] == v.argz && strings[1] == v.argz + 1);
  CHECK (strings[2] == v.argz + 3 && strings[3] == NULL);
  v = vector ("a");
  argz_extract (v.argz, v.length, strings);
  CHECK (strings[0] == v.argz && strings[1] == NULL);
}

FIX (separators, 5, "argz_create_sep() and argz_add_sep() add no empty strings")
{
  static const struct { const char *string, *contents; } cases[] =
    {
      { "a:bc:d", "a|bc|d" }, { "a", "a" }, { "a::b", "a|b" },
      { ":::a:b", "a|b" }, { "a:", "a|" }, { "a::", "a|" }, { ":", "" },
      { "::", "" }
    };
  for (size_t i = 0; i < sizeof cases / sizeof *cases; i++)
    {
      struct vector v, w = vector ("x");
      CHECK (argz_create_sep (cases[i].string, ':', &v.argz, &v.length) == 0);
      CHECK (is (v, cases[i].contents));
      char contents[20];
      snprintf (contents, sizeof contents, "x|%s", cases[i].contents);
      CHECK (argz_add_sep (&w.argz, &w.length, cases[i].string, ':') == 0);
      CHECK (is (w, contents));
    }
  struct vector v = { invalid, 1 };
  CHECK (argz_create_sep ("", ':', &v.argz, &v.length) == 0);
  CHECK (v.argz == NULL && v.length == 0);
}

FIX (add_sep_leak, 10, "argz_add_sep() doesn't leak memory")
{
  static char string[1 << 18];
  struct rusage before, after;
  memset (string, 'a', sizeof string - 1);
  getrusage (RUSAGE_SELF, &before);
  for (int i = 0; i < 400; i++)
    {
      char *argz = NULL;
      size_t length = 0;
      CHECK (argz_add_sep (&argz, &length, string, ':') == 0);
      free (argz);
    }
  getrusage (RUSAGE_SELF, &after);
  /* That would be 100 MB. */
  CHECK (after.ru_maxrss - before.ru_maxrss < 50000);
}

TEST (delete, 5, "argz_delete() removes an entry")
{
  struct vector v = vector ("a|bcd||e");
  argz_delete (&v.argz, &v.length, v.argz + 2);
  CHECK (is (v, "a||e"));
  argz_delete (&v.argz, &v.length, v.argz + 3);
  CHECK (is (v, "a|"));
  argz_delete (&v.argz, &v.length, v.argz);
  CHECK (is (v, ""));
  argz_delete (&v.argz, &v.length, v.argz);
  CHECK (v.argz == NULL && v.length == 0);
}

TEST (insert, 5, "argz_add(), argz_append() and argz_insert() add entries")
{
  struct vector v = { NULL, 0 };
  CHECK (argz_add (&v.argz, &v.length, "b") == 0);
  CHECK (argz_append (&v.argz, &v.length, "c\0", 3) == 0);
  CHECK (is (v, "b|c|"));
  CHECK (argz_insert (&v.argz, &v.length, v.argz, "aa") == 0);
  CHECK (is (v, "aa|b|c|"));
  CHECK (argz_insert (&v.argz, &v.length, v.argz + 5, "") == 0);
  CHECK (is (v, "aa|b||c|"));
  CHECK (argz_insert (&v.argz, &v.length, NULL, "z") == 0);
  CHECK (is (v, "aa|b||c||z"));
  CHECK (argz_count (v.argz, v.length) == 6);
}

FIX (replace, 5, "argz_replace() adds to its counter, and accepts none")
{
  struct vector v = vector ("a.b|b|x.y");
  unsigned count = 0;
  CHECK (argz_replace (&v.argz, &v.length, ".", "11", &count) == 0);
  CHECK (is (v, "a11b|b|x11y") && count == 2);
  CHECK (argz_replace (&v.argz, &v.length, "11y", "1", &count) == 0);
  CHECK (argz_replace (&v.argz, &v.length, "none", "x", &count) == 0);
  CHECK (is (v, "a11b|b|x1") && count == 3);
  CHECK (argz_replace (&v.argz, &v.length, "1", "", NULL) == 0);
  CHECK (is (v, "ab|b|x"));
  CHECK (argz_replace (&v.argz, &v.length, "", "x", NULL) == 0);
  CHECK (is (v, "ab|b|x"));
}
