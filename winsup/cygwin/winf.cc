/* winf.cc

This software is a copyrighted work licensed under the terms of the
Cygwin license.  Please consult the file "CYGWIN_LICENSE" for
details. */

#include "winsup.h"
#include <stdlib.h>
#include "cygerrno.h"
#include "security.h"
#include "path.h"
#include "fhandler.h"
#include "dtable.h"
#include "cygheap.h"
#include "tls_pbuf.h"
#include "winf.h"
#include "sys/cygwin.h"

void
linebuf::finish (bool cmdlenoverflow_ok)
{
  if (!ix)
    add ("", 1);
  else
    {
      if (ix-- > MAXCYGWINCMDLEN && cmdlenoverflow_ok)
	ix = MAXCYGWINCMDLEN - 1;
      buf[ix] = '\0';
    }
}

void
linebuf::add (const char *what, int len)
{
  size_t newix = ix + len;
  if (newix >= alloced || !buf)
    {
      alloced += LINE_BUF_CHUNK + newix;
      buf = (char *) realloc (buf, alloced + 1);
    }
  memcpy (buf + ix, what, len);
  ix = newix;
  buf[ix] = '\0';
}

void
linebuf::prepend (const char *what, int len)
{
  int buflen;
  size_t newix;
  if ((newix = ix + len) >= alloced)
    {
      alloced += LINE_BUF_CHUNK + newix;
      buf = (char *) realloc (buf, alloced + 1);
      buf[ix] = '\0';
    }
  if ((buflen = strlen (buf)))
      memmove (buf + len, buf, buflen + 1);
  else
      buf[newix] = '\0';
  memcpy (buf, what, len);
  ix = newix;
}

/* To cmd.exe, these are special outside of double quotes, and % everywhere. */
#define CMD_SPECIAL "&|<>^()"

/* Add A, an argument of a batch file, which cmd.exe reads, but which the batch
   file often passes on to a program.  In \", the program sees an ordinary
   character, but cmd.exe sees where quotes begin or end.  So keep track of what
   both of them think.  If one of them needs the next character to be in quotes,
   but it isn't, put a quote before it, which changes both.

   An odd number of double quotes in A leaves cmd.exe in quotes.  If EVEN is
   set, use "" for them then.  That doesn't confuse cmd.exe, but only programs
   with a C library of 2008 or later know it. */
void
linebuf::add_batch_arg (const char *a, bool quote, bool even)
{
  const char *escaped_quote = "\\\"";
  if (even)
    for (const char *p = a; (p = strchr (p, '"')); p++)
      escaped_quote = *escaped_quote == '"' ? "\\\"" : "\"\"";

  bool in_cmd = quote, in_program = quote;
  if (quote)
    add ("\"", 1);
  while (1)
    {
      /* cmd.exe drops carriage returns.  Do that before counting. */
      int n = 0;
      for (; *a == '\\' || *a == '\r'; a++)
	if (*a == '\\')
	  n++;
      char c = *a++;
      bool toggle = c ? (!in_cmd && strchr (CMD_SPECIAL, c))
			|| (!in_program && strchr (" \t", c))
		      : in_program;
      for (int i = toggle || c == '"' ? 2 * n : n; i > 0; i--)
	add ("\\", 1);
      if (toggle)
	{
	  add ("\"", 1);
	  in_cmd = !in_cmd;
	  in_program = !in_program;
	}
      if (!c)
	break;
      if (c == '"')
	{
	  add (escaped_quote, 2);
	  if (*escaped_quote == '\\')
	    in_cmd = !in_cmd;
	}
      else if (c == '%')
	/* Keep cmd.exe from replacing %NAME%, with an empty part of %cd%. */
	add ("%%cd:~,%");
      else
	add (&c, 1);
    }
  add (" ", 1);
}

/* Add the whole command line of a batch file.  Windows puts "cmd.exe /c" before
   that. */
bool
linebuf::add_batch_args (av& newargv, const char *real_path)
{
  bool special = false;
  for (int i = 1; i < newargv.argc; i++)
    if (strchr (newargv[i], '\n'))
      {
	/* cmd.exe would ignore the rest. */
	set_errno (EINVAL);
	return false;
      }
    else if (strpbrk (newargv[i], CMD_SPECIAL))
      special = true;

  /* If the command line begins with a quote, cmd.exe removes that and the last
     one.  So put the whole line into quotes, too. */
  bool quote = strpbrk (real_path, CMD_SPECIAL " \t=,;");
  if (quote)
    add ("\"", 1);
  add_batch_arg (real_path, quote, false);
  /* "=", "," and ";" separate the arguments of a batch file, but some want to
     get "--option=value" as two arguments.  So don't quote these. */
  for (int i = 1; i < newargv.argc; i++)
    add_batch_arg (newargv[i],
		   !*newargv[i]
		   || strpbrk (newargv[i], CMD_SPECIAL " \t\r\""),
		   special);
  if (quote)
    {
      ix--;
      add ("\" ", 2);
    }
  return true;
}

bool
linebuf::fromargv (av& newargv, const char *real_path, bool cmdlenoverflow_ok)
{
  bool success = true;
  int i = 0;
  const char *ext = strrchr (real_path, '.');
  if (ext && (ascii_strcasematch (ext, ".bat")
	      || ascii_strcasematch (ext, ".cmd")))
    {
      if (!add_batch_args (newargv, real_path))
	return false;
      i = newargv.argc;
    }
  for (; i < newargv.argc; i++)
    {
      char *p = NULL;
      const char *a;

      a = i ? newargv[i] : (char *) real_path;
      int len = strlen (a);
      if (len != 0 && !strpbrk (a, " \t\n\r\""))
	add (a, len);
      else
	{
	  add ("\"", 1);
	  /* Handle embedded special characters " and \.
	     A " is always preceded by a \.
	     A \ is not special unless it precedes a ".  If it does,
	     then all preceding \'s must be doubled to avoid having
	     the Windows command line parser interpret the \ as quoting
	     the ".  This rule applies to a string of \'s before the end
	     of the string, since cygwin/windows uses a " to delimit the
	     argument. */
	  for (; (p = strpbrk (a, "\"\\")); a = ++p)
	    {
	      add (a, p - a);
	      /* Find length of string of backslashes */
	      int n = strspn (p, "\\");
	      if (!n)
		add ("\\\"", 2);	/* No backslashes, so it must be a ".
					       The " has to be protected with a backslash. */
	      else
		{
		  add (p, n);	/* Add the run of backslashes */
		  /* Need to double up all of the preceding
		     backslashes if they precede a quote or EOS. */
		  if (!p[n] || p[n] == '"')
		    add (p, n);
		  p += n - 1;		/* Point to last backslash */
		}
	    }
	  if (*a)
	    add (a);
	  add ("\"", 1);
	}
      add (" ", 1);
    }

  finish (cmdlenoverflow_ok);

  if (ix >= MAXWINCMDLEN)
    {
      debug_printf ("command line too long (>32K), return E2BIG");
      set_errno (E2BIG);
      success = false;
    }

  return success;
}

int
av::unshift (const char *what)
{
  char **av;
  av = (char **) crealloc (argv, (argc + 2) * sizeof (char *));
  if (!av)
    return 0;

  argv = av;
  memmove (argv + 1, argv, (argc + 1) * sizeof (char *));
  *argv = cstrdup1 (what);
  calloced++;
  argc++;
  return 1;
}
