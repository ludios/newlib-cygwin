/* Copyright (C) 2002 by  Red Hat, Incorporated. All rights reserved.
 *
 * Permission to use, copy, modify, and distribute this software
 * is freely granted, provided that this notice is preserved.
 */
#ifndef _NO_WORDEXP

#include <sys/param.h>
#include <sys/stat.h>

#include <ctype.h>
#include <errno.h>
#include <langinfo.h>
#include <locale.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <wchar.h>
#include <sys/wait.h>
#include <sys/queue.h>

#include <wordexp.h>
#include "wordexp2.h"

/* The upper bits of the flags count how deeply quotes and substitutions are
   nested, because each level needs some space on the stack. */
#define LEVEL 0x10000
#define MAX_LEVELS 1000

static int skip_to(const char **, char, int, int);

/* Return the length of the first character of a string that isn't empty.  In
   some charsets, the second byte of a character can be a \, ` or |. */
static size_t
char_length(const char *p)
{
  mbstate_t state;
  size_t len;

  memset(&state, 0, sizeof(state));
  len = mbrlen(p, MB_CUR_MAX, &state);
  return len == 0 || len > MB_CUR_MAX ? 1 : len;
}

/* Skip the $ at *PP, and the substitution that it may begin. */
static int
skip_dollar(const char **pp, char end, int quoted, int flags)
{
  const char *p = *pp;
  const char *name, *op;
  int nocmd = flags & WRDE_NOCMD;
  int depth;
  int err;

  switch (p[1])
    {
    case '(':
      if (nocmd)
        {
          /* Only allow $((...)) with numbers, because the shell evaluates the
             value of a variable as an expression, too, which can contain a
             command, e.g. a[$(command)]. */
          depth = 0;
          for (p += 2; *p && strchr("0123456789+-*/% \t()", *p); p++)
            {
              depth += (*p == '(') - (*p == ')');
              if (depth <= 0)
                break;
            }
          if (depth != 0 || p[0] != ')' || p[1] != ')')
            return WRDE_CMDSUB;
          *pp = p + 2;
          return 0;
        }
      *pp += 2;
      return skip_to(pp, ')', 0, flags);

    case '[':
      if (nocmd)
        return WRDE_CMDSUB;
      *pp += 2;
      return skip_to(pp, ']', 0, flags);

    case '{':
      *pp += 2;
      if (!nocmd)
        return skip_to(pp, '}', quoted, flags);

      /* Only allow ${name}, ${#name} and ${name OPERATOR word}, because some
         of the others evaluate the value of the variable. */
      name = *pp;
      p = name + (*name == '#');
      if (isalnum((unsigned char)*p) || *p == '_')
        while (isalnum((unsigned char)*p) || *p == '_')
          p++;
      else if (*p && strchr("*@#?$-", *p))
        p++;
      op = p + (*p == ':');
      if (*p != '}'
          && (!*op || !strchr(*p == ':' ? "-=?+" : "-=?+#%/^,", *op)))
        return *p ? WRDE_CMDSUB : WRDE_SYNTAX;
      /* The shell would see the rest of the words in another charset. */
      if (*op == '=' && (!strncmp(name, "LC_", 3) || !strncmp(name, "LANG", 4)))
        return WRDE_CMDSUB;

      err = skip_to(pp, '}', quoted, flags);
      if (err)
        return err;
      /* In the word, <(...) is a command, too, and shells don't agree on what
         quotes and backslashes mean, so don't rely on them. */
      for (p = op; p < *pp; p++)
        if (*p == '`' || (*p == '$' && p[-1] == '\\')
            || (strchr("([\\'", *p) && strchr("$<>\n", p[-1])))
          return WRDE_CMDSUB;
      return 0;

    case '\'':
      if (end == '"')
        break;
      /* Not all shells know $'...', in which a \ can quote a '. */
      if (nocmd)
        return WRDE_CMDSUB;
      *pp += 2;
      return skip_to(pp, '\'', 0, flags);

    case '$':
      /* When bash looks for the end of "$$(...", it skips a $(...). */
      if (nocmd && p[2] && strchr("({[", p[2]))
        return WRDE_CMDSUB;
      *pp += 2;
      return 0;

    case '\\':
      /* The shell removes \<newline>, so this could be $\<newline>(command). */
      if (nocmd)
        return WRDE_CMDSUB;
      break;
    }

  ++*pp;
  return 0;
}

/* Skip the character at *PP, and the quotes or substitution that it begins.
   This is in something that ends with END, and in "${...}" if QUOTED. */
static int
skip_one(const char **pp, char end, int quoted, int flags)
{
  const char *p = *pp;
  int nocmd = flags & WRDE_NOCMD;

  if (*p == '\\')
    {
      if (!p[1])
        return WRDE_SYNTAX;
      *pp += 1 + char_length(p + 1);
      return 0;
    }

  /* In `...` and $'...', only a \ is special. */
  if (end != '`' && end != '\'')
    switch (*p)
      {
      case '\'':
      case '"':
        if (end == '"')
          break;
        /* Shells don't agree on what quotes mean in "${...}". */
        if (quoted && nocmd)
          return WRDE_CMDSUB;
        ++*pp;
        if (*p == '"')
          return skip_to(pp, '"', 1, flags);
        p = strchr(*pp, '\'');
        if (!p)
          return WRDE_SYNTAX;
        /* Old versions of bash expand '...' in the pattern of ${.../...}. */
        if (end == '}' && nocmd && memchr(*pp, '$', p - *pp))
          return WRDE_CMDSUB;
        *pp = p + 1;
        return 0;

      case '`':
        if (nocmd)
          return WRDE_CMDSUB;
        ++*pp;
        return skip_to(pp, '`', 0, flags);

      case '(':
        if (end != ')')
          break;
        ++*pp;
        return skip_to(pp, ')', 0, flags);

      case '$':
        return skip_dollar(pp, end, quoted, flags);
      }

  *pp += char_length(p);
  return 0;
}

/* Skip everything up to and including the END of quotes or a substitution. */
static int
skip_to(const char **pp, char end, int quoted, int flags)
{
  int err;

  flags += LEVEL;
  if (flags >= MAX_LEVELS * LEVEL)
    return WRDE_NOSPACE;
  while (**pp != end)
    {
      if (!**pp)
        return WRDE_SYNTAX;
      err = skip_one(pp, end, quoted, flags);
      if (err)
        return err;
    }
  ++*pp;
  return 0;
}

/* Copy the words to OUT, for use as arguments in a script, or return an error
   if they can't be used that way.  OUT needs twice the space of WORDS. */
static int
copy_words(char *out, const char *words, int flags)
{
  const char *p;
  const char *begin;
  int err;

  /* In most multibyte charsets, a character can contain a byte such as ` or |,
     and shells don't agree on where a character ends if it's invalid, or don't
     know the charset at all. */
  if ((flags & WRDE_NOCMD) && MB_CUR_MAX > 1
      && strcmp(nl_langinfo(CODESET), "UTF-8") && strpbrk(words, "\n|&;<>(`$"))
    for (p = words; *p; p++)
      if (*p & 0x80)
        return WRDE_CMDSUB;

  p = words;
  while (*p)
    {
      if (strchr("\n|&;<>(){}", *p))
        return WRDE_BADCHAR;
      /* This would begin a comment. */
      if (*p == '#' && (p == words || strchr(" \t\n", p[-1])))
        *out++ = '\\';
      begin = p;
      err = skip_one(&p, '\0', 0, flags);
      if (err)
        return err;
      memcpy(out, begin, p - begin);
      out += p - begin;
    }
  *out = '\0';
  return 0;
}

/* Make a script that prints the expanded words, each followed by a NUL, and
   then another NUL. */
static int
make_script(char **scriptp, const char *words, int flags)
{
  char *script;
  locale_t locale, old_locale;
  int len;
  int err;

  script = malloc(2 * strlen(words) + 200);
  if (!script)
    return WRDE_NOSPACE;

  /* If /bin/sh is bash, use its normal mode, which knows more expansions, and
     ignore the option igncr of Cygwin's bash, which removes each \r even
     between a $ and a (. */
  len = sprintf(script, "%s${BASH_VERSION:+set +o posix}\n%s%sprintf '%%s\\0' ",
                flags & WRDE_SHOWERR ? "" : "exec 2>/dev/null\n",
                flags & WRDE_NOCMD ? "${BASH_VERSION:+set +o igncr}\n" : "",
                flags & WRDE_UNDEF ? "set -u\n" : "");

  /* Look at the words in the same locale as the shell. */
  locale = newlocale(LC_CTYPE_MASK, "", (locale_t)0);
  if (!locale)
    locale = newlocale(LC_CTYPE_MASK, "C", (locale_t)0);
  old_locale = uselocale(locale);
  err = copy_words(script + len, words, flags);
  uselocale(old_locale);
  if (locale)
    freelocale(locale);

  if (err)
    {
      free(script);
      return err;
    }
  strcat(script + len, " ''\n");
  *scriptp = script;
  return 0;
}

/* Run the script, and return its output. */
static int
run_script(struct ewords_entry **entryp, ssize_t *num_words, const char *script,
           int flags)
{
  FILE *f;
  struct ewords_entry *entry, *new_entry;
  size_t size = 500;
  size_t len = 0;
  ssize_t n;
  int status;

  entry = (struct ewords_entry *)malloc(sizeof(struct ewords_entry) + size);
  if (!entry)
    return WRDE_NOSPACE;
  f = popen(script, "re");
  if (!f)
    {
      free(entry);
      return WRDE_NOSPACE;
    }

  *num_words = -1;
  while ((n = read(fileno(f), entry->ewords + len, size - len)) != 0)
    {
      if (n < 0)
        {
          if (errno == EINTR)
            continue;
          break;
        }
      for (; n > 0; n--)
        if (!entry->ewords[len++])
          ++*num_words;
      if (len == size)
        {
          size *= 2;
          new_entry = (struct ewords_entry *)
            realloc(entry, sizeof(struct ewords_entry) + size);
          if (!new_entry)
            {
              n = -1;
              break;
            }
          entry = new_entry;
        }
    }

  /* The status is -1 if somebody else has already waited for the shell. */
  status = pclose(f);
  if (n == 0 && *num_words >= 0 && (status == 0 || status == -1))
    {
      *entryp = entry;
      return 0;
    }
  free(entry);
  if (n != 0 || WIFSIGNALED(status))
    return WRDE_NOSPACE;
  /* This is what bash returns for an undefined variable. */
  if ((flags & WRDE_UNDEF) && WEXITSTATUS(status) == 127)
    return WRDE_BADVAL;
  return WRDE_SYNTAX;
}

/* Note: This implementation of wordexp lets /bin/sh expand the words. */
int
wordexp(const char *__restrict words, wordexp_t *__restrict pwordexp, int flags)
{
  char *script;
  char *eword;
  struct ewords_entry *entry;
  ext_wordv_t *wordv = NULL;
  size_t offs = 0;
  size_t wordc = 0;
  size_t i;
  ssize_t num_words;
  int err;

  if (pwordexp == NULL)
    {
      return WRDE_NOSPACE;
    }

  if (flags & WRDE_REUSE)
    {
      wordfree(pwordexp);
      pwordexp->we_wordc = 0;
    }

  err = make_script(&script, words, flags);
  if (!err)
    {
      err = run_script(&entry, &num_words, script, flags);
      free(script);
    }

  if (flags & WRDE_DOOFFS)
    offs = pwordexp->we_offs;
  if ((flags & WRDE_APPEND) && pwordexp->we_wordv)
    {
      wordv = WE_WORDV_TO_EXT_WORDV(pwordexp->we_wordv);
      offs = pwordexp->we_offs;
      wordc = pwordexp->we_wordc;
    }

  if (!err)
    {
      ext_wordv_t *new_wordv = (ext_wordv_t *)
        realloc(wordv, sizeof(ext_wordv_t) + (offs + wordc + num_words) * sizeof(char *));
      if (new_wordv)
        {
          if (!wordv)
            {
              SLIST_INIT(&new_wordv->list);
              for (i = 0; i < offs; i++)
                new_wordv->we_wordv[i] = NULL;
            }
          wordv = new_wordv;
        }
      else
        {
          free(entry);
          err = WRDE_NOSPACE;
        }
    }

  if (err)
    {
      if (err == WRDE_NOSPACE && !wordv)
        {
          pwordexp->we_wordc = 0;
          pwordexp->we_wordv = NULL;
        }
      return err;
    }

  SLIST_INSERT_HEAD(&wordv->list, entry, next);
  for (eword = entry->ewords; num_words > 0; num_words--)
    {
      wordv->we_wordv[offs + wordc++] = eword;
      eword += strlen(eword) + 1;
    }
  wordv->we_wordv[offs + wordc] = NULL;

  pwordexp->we_wordc = wordc;
  pwordexp->we_wordv = wordv->we_wordv;
  pwordexp->we_offs = offs;
  return WRDE_SUCCESS;
}
#endif /* !_NO_WORDEXP  */
