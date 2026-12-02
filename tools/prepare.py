"""Copy pristine GNU nano sources and apply explicit Human68k changes."""
import pathlib
import shutil
import sys

upstream, out = map(pathlib.Path, sys.argv[1:])
out.mkdir(parents=True, exist_ok=True)
for path in (upstream / 'src').glob('*'):
    if path.suffix in ('.c', '.h'):
        shutil.copy2(path, out / path.name)
(out / 'revision.h').write_text('/* GNU nano release tarball. */\n')

def replace(name, old, new):
    path = out / name
    text = path.read_text()
    if old not in text:
        raise SystemExit(f'Patch context missing: {name}: {old!r}')
    path.write_text(text.replace(old, new))

replace('nano.c', 'printf("\\x1B[?2004l");', '/* Human68k has no bracketed-paste mode. */')
replace('nano.c', 'printf("\\x1B[?2004h");', '/* Human68k has no bracketed-paste mode. */')
replace('nano.c', 'void do_suspend(void)\n{', 'void do_suspend(void)\n{\n\tstatusline(AHEM, _("Job control is unavailable on Human68k"));\n\treturn;')
replace('files.c', 'void execute_command(const char *command)\n{', 'void execute_command(const char *command)\n{\n\t(void)command;\n\tstatusline(AHEM, _("External commands are unavailable on Human68k"));')
replace('files.c', 'open(full_filename, O_RDONLY)', 'open(full_filename, O_RDONLY | O_BINARY)')
replace('files.c', 'O_WRONLY | O_CREAT |', 'O_BINARY | O_WRONLY | O_CREAT |')

# Most disk lines fit in a single block. Copy these directly to their final
# nodes. Only a line spanning reads needs the reusable assembly buffer.
replace('files.c', '''\tint onevalue;
\t\t/* The current value we read from the file, either a byte or EOF. */''',
        '''\tchar block[1024], *next = block, *end = block;
\tint read_error = 0;''')
files = (out / 'files.c').read_text()
start = files.index('\t/* Read in the entire file, byte by byte, line by line. */')
stop = files.index('\t\tbottomline->next = make_new_node(bottomline);', start)
replace('files.c', files[start:stop], r'''	while (!control_C_was_pressed) {
		char *newline, *data;
		if (fd > 0) {
			if (next == end) {
				if (feof(f) || ferror(f))
					break;
				size_t got = fread(block, 1, sizeof(block), f);
				if (ferror(f))
					read_error = errno;
				if (got == 0 || control_C_was_pressed)
					break;
				next = block;
				end = block + got;
			}
			newline = memchr(next, '\n', end - next);
		} else {
			/* fd == 0 denotes stdin or a pipe; allow one-byte reads. */
			int byte = getc_unlocked(f);
			if (byte == EOF || control_C_was_pressed)
				break;
			block[0] = (char)byte;
			next = block;
			end = block + 1;
			newline = (byte == '\n') ? next : NULL;
		}

		size_t amount = (newline ? newline : end) - next;
		if (len == 0 && newline)
			data = next;
		else {
			size_t needed = len + amount;
			if (needed > bufsize) {
				/* Allow moderate growth without reserving a second huge line. */
				size_t extra = (bufsize < 8192) ? bufsize : 8192;
				bufsize = needed + extra;
				buf = nrealloc(buf, bufsize);
			}
			memcpy(buf + len, next, amount);
			data = buf;
		}
		len += amount;
		next += amount;
		if (!newline)
			continue;
		next++;

#ifndef NANO_TINY
		if (len > 0 && data[len - 1] == '\r' && !ISSET(NO_CONVERT)) {
			if (num_lines == 0)
				format = DOS_FILE;
			len--;
		}
#endif
		bottomline->data = encode_data(data, len);
''')
replace('files.c', '\terrornumber = errno;\n\n#ifdef HAVE_FUNLOCKFILE',
        '\terrornumber = read_error ? read_error : errno;\n\n#ifdef HAVE_FUNLOCKFILE')
replace('files.c', r'''	recode_NUL_to_LF(text, length);
	text[length] = '\0';

	return copy_of(text);''', '''\trecode_NUL_to_LF(text, length);
\treturn measured_copy(text, length);''')

# Only the suffix containing a nano-encoded NUL needs conversion and restoration.
replace('files.c', '\t\tdata_len = recode_LF_to_NUL(line->data);', r'''		char *suffix = line->data;
		while (*suffix && *suffix != '\n')
			suffix++;
		size_t encoded = *suffix ? recode_LF_to_NUL(suffix) : 0;
		data_len = (suffix - line->data) + encoded;''')
replace('files.c', '\t\trecode_NUL_to_LF(line->data, data_len);',
        '\t\tif (encoded > 0)\n\t\t\trecode_NUL_to_LF(suffix, encoded);')

# Human68k cannot use dot-prefixed Unix configuration filenames.  Read
# /etc/nanorc on the current drive; -f and -I retain their upstream behavior.
replace('rcfile.c', '''#ifndef RCFILE_NAME
#define HOME_RC_NAME  ".nanorc"
#define RCFILE_NAME  "nanorc"
#else
#define HOME_RC_NAME  RCFILE_NAME
#endif''', '/* Human68k configuration uses SYSCONFDIR/nanorc. */')
replace('rcfile.c',
        '/* Process the nanorc file that was specified on the command line (if any),\n'
        ' * and otherwise the system-wide rcfile followed by the user\'s rcfile. */',
        '/* Read the explicitly selected rcfile, or /etc/nanorc on this drive. */')
replace('rcfile.c', '''\t\tconst char *xdgconfdir;

\t\tif (have_nanorc(SYSCONFDIR, "/nanorc"))
\t\t\tparse_one_nanorc();

\t\tget_homedir();
\t\txdgconfdir = getenv("XDG_CONFIG_HOME");

\t\t/* Now try to find a nanorc file in the user's home directory or in the
\t\t * XDG configuration directories, and process the first one found. */
\t\tif (have_nanorc(homedir, "/" HOME_RC_NAME) ||
\t\t\t\t\thave_nanorc(xdgconfdir, "/nano/" RCFILE_NAME) ||
\t\t\t\t\thave_nanorc(homedir, "/.config/nano/" RCFILE_NAME))
\t\t\tparse_one_nanorc();
\t\telse if (homedir == NULL && xdgconfdir == NULL)
\t\t\tjot_error(N_("I can't find my home directory!  Wah!"));''',
        '\t\t/* Human68k: one drive-root configuration, independent of HOME. */\n'
        '\t\tif (have_nanorc(SYSCONFDIR, "/nanorc"))\n'
        '\t\t\tparse_one_nanorc();')

# Keep history data in a Human68k-compatible directory under HOME.  Preserve
# nano's history format and opt-in historylog/positionlog behavior.
replace('history.c', '#define SEARCH_HISTORY  "search_history"',
        '#define SEARCH_HISTORY  "nano_history"')
history_text = (out / 'history.c').read_text()
history_begin = history_text.index('bool have_statedir(void)\n{')
history_end = history_text.index('/* Load the histories for Search, Replace With, and Execute Command. */',
                                 history_begin)
replace('history.c', history_text[history_begin:history_end], r'''bool have_statedir(void)
{
	struct stat dirinfo;
	char *directory;
	const char *last, *character;

	get_homedir();
	if (homedir == NULL)
		return FALSE;

	/* Inspect characters, not bytes: a CP932 trail byte can be '\\'. */
	last = homedir;
	for (character = homedir; *character; character += char_length(character))
		last = character;
	directory = concatenate(homedir, (*last == '/' || *last == '\\') ? "etc" : "/etc");
	if (stat(directory, &dirinfo) < 0) {
		if (mkdir(directory, S_IRWXU) < 0) {
			jot_error(N_("Unable to create directory %s: %s\n"
								"It is required for saving/loading "
								"search history or cursor positions.\n"),
								directory, strerror(errno));
			free(directory);
			return FALSE;
		}
	} else if (!S_ISDIR(dirinfo.st_mode)) {
		jot_error(N_("Path %s is not a directory and needs to be.\n"
								"Nano will be unable to load or save "
								"search history or cursor positions.\n"), directory);
		free(directory);
		return FALSE;
	}

	free(statedir);
	statedir = concatenate(directory, "/");
	free(directory);
	free(registername);
	registername = concatenate(statedir, POSITION_HISTORY);
	return TRUE;
}

''')

# A Human68k position entry starts with a drive letter (possibly after
# anchors).  Keep that prefix when extracting its absolute filename.
replace('history.c', '\t\tstanza = strchr(phrase, \'/\');',
        '\t\tstanza = strchr(phrase, \'/\');\n'
        '\t\tif (stanza && stanza >= phrase + 2 && stanza[-1] == \':\')\n'
        '\t\t\tstanza -= 2;')

# Deleting near column zero cannot pan an already left-aligned viewport.
# Keep multiline-state checking and one-line repainting active in this case.
replace('cut.c',
        'else if (united_sidescroll && openfile->placewewant < openfile->brink + CUSHION)',
        'else if (united_sidescroll && openfile->brink > 0 &&\n'
        '\t\t\t\topenfile->placewewant < openfile->brink + CUSHION)')

# Scroll and refresh already know the target's screen row. Share the drawing
# loop with update_softwrapped_line(), whose other callers still need a lookup.
winio = (out / 'winio.c').read_text()
start = winio.index('/* Redraw all the chunks of the given line')
decls = winio.index('\tint starting_row;', start)
lookup = winio.index('\tif (line == openfile->edittop)', decls)
bounds = winio.index('\t/* If the first chunk is offscreen', lookup)
replace('winio.c', winio[start:bounds], '''/* Draw a logical line at its known first visible screen row. */
static int draw_softwrapped_line_at(linestruct *line, int row)
{
''' + winio[decls:lookup].replace('size_t from_col = 0;',
        'size_t from_col = (line == openfile->edittop) ? openfile->firstcolumn : 0;'))
replace('winio.c', '\treturn (row - starting_row);\n}\n#endif',
        '''\treturn (row - starting_row);
}

/* Locate a line for a caller that did not traverse the viewport. */
int update_softwrapped_line(linestruct *line)
{
\tint row = 0;
\tif (line != openfile->edittop) {
\t\trow -= chunk_for(openfile->firstcolumn, openfile->edittop);
\t\tfor (linestruct *scan = openfile->edittop; scan && scan != line; scan = scan->next)
\t\t\trow += 1 + extra_chunks_in(scan);
\t}
\treturn draw_softwrapped_line_at(line, row);
}
#endif

static int draw_line_at(linestruct *line, int row)
{
#ifndef NANO_TINY
\tif (ISSET(SOFTWRAP))
\t\treturn draw_softwrapped_line_at(line, row);
#endif
\treturn update_line(line, (line == openfile->current) ? openfile->current_x : 0);
}''')
replace('winio.c', '\tint nrows = 1;\n\n\t/* Move the top line',
        '\tint nrows = 1;\n\tint row = 0;\n\n\t/* Move the top line')
replace('winio.c', '''\tif (direction == FORWARD)
\t\tgo_forward_chunks(editwinrows - nrows, &line, &leftedge);''',
        '''\tif (direction == FORWARD) {
\t\tint requested = editwinrows - nrows;
\t\t/* At EOF the window may have empty rows below the last chunk. */
\t\trow = requested - go_forward_chunks(requested, &line, &leftedge);
\t}''')
replace('winio.c', '''\t\tnrows += chunk_for(leftedge, line);

\t\t/* Don't compensate for the chunks that are offscreen. */
\t\tif (line == openfile->edittop)
\t\t\tnrows -= chunk_for(openfile->firstcolumn, line);''',
        '''\t\tint preceding = chunk_for(leftedge, line);
\t\tnrows += preceding;
\t\tif (line == openfile->edittop) {
\t\t\tnrows -= chunk_for(openfile->firstcolumn, line);
\t\t\trow = 0;
\t\t} else
\t\t\trow -= preceding;''')
replace('winio.c', '\t\tnrows -= update_line(line, (line == openfile->current) ? openfile->current_x : 0);',
        '\t\tint drawn = draw_line_at(line, row);\n\t\tnrows -= drawn;\n\t\trow += drawn;')
replace('winio.c', '\t\trow += update_line(line, (line == openfile->current) ? openfile->current_x : 0);',
        '\t\trow += draw_line_at(line, row);')
replace('winio.c', 'size_t get_chunk_and_edge(size_t column, linestruct *line, size_t *leftedge)\n{',
        '''size_t get_chunk_and_edge(size_t column, linestruct *line, size_t *leftedge)
{
\tif (column == 0) {
\t\tif (leftedge)
\t\t\t*leftedge = 0;
\t\treturn 0;
\t}
''')

# The wrap scan dominates repeated viewport traversal on a 68000.
replace('winio.c', '''		breaking_col = (*text == '\\t' ? rightside : column);
		text += advance_over(text, &column);''',
        '''		breaking_col = (*text == '\\t' ? rightside : column);
		/* Printable ASCII always occupies one byte and one column. */
		if ((unsigned char)*text >= 0x20 && (unsigned char)*text < 0x7f) {
			text++;
			column++;
		} else
			text += advance_over(text, &column);''')

# Accelerate only syntax rules; ordinary search expressions keep regexec.
replace('definitions.h', 'typedef struct colortype {',
        'typedef struct colortype {\n\tint x68_start_kind, x68_end_kind;')
replace('rcfile.c', '\t\tregex_t *start_rgx = NULL, *end_rgx = NULL;',
        '\t\tint start_kind = 0, end_kind = 0;\n\t\tregex_t *start_rgx = NULL, *end_rgx = NULL;')
replace('rcfile.c', '\t\tif (ptr == NULL || !compile(regexstring, rex_flags, &start_rgx))',
        '\t\tif (ptr) start_kind = x68_syntax_kind(regexstring, rex_flags);\n'
        '\t\tif (ptr == NULL || ((expectend || !x68_syntax_word_only(start_kind)) &&\n'
        '\t\t\t\t!compile(regexstring, rex_flags, &start_rgx)))')
replace('rcfile.c', '\t\t\tif (ptr == NULL || !compile(regexstring, rex_flags, &end_rgx))',
        '\t\t\tif (ptr) end_kind = x68_syntax_kind(regexstring, rex_flags);\n'
        '\t\t\tif (ptr == NULL || !compile(regexstring, rex_flags, &end_rgx))')
replace('rcfile.c', '\t\tnewcolor->start = start_rgx;',
        '\t\tnewcolor->x68_start_kind = start_kind;\n\t\tnewcolor->x68_end_kind = end_kind;\n\t\tnewcolor->start = start_rgx;')
replace('winio.c', '''regexec(varnish->start, &line->data[index], 1,
								&match, (index == 0) ? 0 : REG_NOTBOL)''',
        '''x68_syntax_paint_single(varnish->x68_start_kind, varnish->start,
								&line->data[index], &match, index == 0)''')
for name, owner in [('color.c', 'ink'), ('winio.c', 'varnish')]:
    for part in ('start', 'end'):
        replace(name, f'regexec({owner}->{part},',
                f'x68_syntax_exec({owner}->x68_{part}_kind, {owner}->{part},')

# Register the default syntax before options/rcfiles, then use nano's normal
# lazy parser and selector.  Later user syntaxes take precedence as usual.
replace('rcfile.c', '#include <unistd.h>', '#include <unistd.h>\n#include "builtin_syntax.h"')
replace('rcfile.c', '\tFILE *rcstream;\n\n\t/* Don\'t open directories, character files, or block files. */',
        '\tFILE *rcstream;\n\tbool builtin = !strcmp(file, X68_BUILTIN_C_NAME);\n\n'
        '\t/* Don\'t open directories, character files, or block files. */')
replace('rcfile.c', '\tif (access(file, R_OK) == 0 && !is_good_file(file))',
        '\tif (!builtin && access(file, R_OK) == 0 && !is_good_file(file))')
replace('rcfile.c', '\trcstream = fopen(file, "rb");',
        '\trcstream = builtin ? fmemopen((void *)x68_builtin_c, sizeof(x68_builtin_c) - 1, "r") : fopen(file, "rb");')
replace('rcfile.c', '/* Expand globs in the passed name, and parse the resultant files. */',
        '''/* Built-in defaults also work with -I, which skips external rcfiles. */
void x68_load_builtin_syntax(void)
{
    static bool loaded = FALSE;
    if (loaded) return;
    loaded = TRUE;
    parse_one_include(X68_BUILTIN_C_NAME, NULL);
}

/* Expand globs in the passed name, and parse the resultant files. */''')
replace('nano.c', '\t/* Set a sensible default, different from what Pico does. */',
        '\tx68_load_builtin_syntax();\n\n\t/* Set a sensible default, different from what Pico does. */')

# Display the active nano binding, including nanorc rebindings, in Human68k's
# hardware function-key row.  This row is separate from nano's two help rows.
replace('winio.c', '/* Display the shortcut list corresponding to menu on the last two rows',
        '''/* Synchronize the console's F1--F10 labels with the active menu. */
static void update_function_labels(int menu)
{
    static int previous_menu = -1;
    static const keystruct *previous_keys;
    static const funcstruct *previous_functions;
    const char *tags[10] = {0};
    bool seen[10] = {0};
    const keystruct *key;
    const funcstruct *function;
    /* Bindings are populated before editing. Recompute on a menu/list change. */
    if (menu == previous_menu && sclist == previous_keys && allfuncs == previous_functions)
        return;
    previous_menu = menu; previous_keys = sclist; previous_functions = allfuncs;
    for (key = sclist; key; key = key->next) {
        int index = key->keycode - KEY_F(1);
        if (!(key->menus & menu) || index < 0 || index >= 10 || seen[index])
            continue;
        seen[index] = TRUE;
        for (function = allfuncs; function; function = function->next)
            if (function->func == key->func && (function->menus & menu)) {
                tags[index] = function->tag;
                break;
            }
        /* Prompt editing can reuse a main-menu function, such as Cut. */
        if (!tags[index])
            for (function = allfuncs; function; function = function->next)
                if (function->func == key->func) {
                    tags[index] = function->tag;
                    break;
                }
        if (!tags[index]) tags[index] = "?";
    }
    x68_set_function_labels(tags);
}

/* Display the shortcut list corresponding to menu on the last two rows''')
replace('winio.c', 'static int *key_buffer = NULL;',
        'static void update_function_labels(int menu);\n\nstatic int *key_buffer = NULL;')
replace('winio.c', '\t/* Before reading the first keycode, display any pending screen updates. */\n\tdoupdate();',
        '\t/* Include confirmation dialogs that do not call bottombars(). */\n'
        '\tupdate_function_labels(currmenu);\n\n'
        '\t/* Before reading the first keycode, display any pending screen updates. */\n\tdoupdate();')

# Native CP932: character boundaries and display columns, without pretending
# that the Human68k console understands Unicode/UTF-8.
replace('definitions.h', '#define MAXCHARLEN  1', '#define MAXCHARLEN  2')
replace('chars.c', 'return ((*c & 0x60) == 0 || *c == DEL_CODE);',
        'return ((unsigned char)*c < 0x20 || (unsigned char)*c == DEL_CODE);')
replace('chars.c', '#include "prototypes.h"', '#include "prototypes.h"\n#include "cp932.h"')
replace('chars.c', 'int char_length(const char *pointer)\n{',
        'int char_length(const char *pointer)\n{\n'
        '\tif (sjis_lead((unsigned char)pointer[0]) && sjis_trail((unsigned char)pointer[1]))\n'
        '\t\treturn 2;\n')
replace('chars.c', '''\twhile (*pointer) {
\t\tpointer += char_length(pointer);
\t\tcount++;
\t}''', '''\twhile (*pointer) {
\t\tconst char *run = pointer;
\t\twhile ((signed char)*pointer > 0)
\t\t\tpointer++;
\t\tcount += pointer - run;
\t\tif (*pointer) {
\t\t\tpointer += char_length(pointer);
\t\t\tcount++;
\t\t}
\t}''')
replace('chars.c', 'int advance_over(const char *string, size_t *column)\n{',
        'int advance_over(const char *string, size_t *column)\n{\n'
        '\tif ((unsigned char)*string >= 0x80) {\n'
        '\t\tint length = char_length(string); *column += length; return length;\n\t}\n')
replace('chars.c', '\treturn (pos == 0 ? 0 : pos - 1);', '''\tif (pos == 0)
\t\treturn 0;
\tsize_t last = pos - 1;
\tif (!sjis_trail((unsigned char)buf[last]))
\t\treturn last;

\t/* Every possible lead is itself a valid trail. From the preceding
\t * unambiguous boundary, pairs consume consecutive leads two at a time. */
\tsize_t first = last;
\twhile (first > 0 && sjis_lead((unsigned char)buf[first - 1]))
\t\tfirst--;
\treturn last - ((last - first) & 1);''')

# These shared coordinate functions are used by cursor motion, syntax painting,
# selections and prompts. Printable ASCII advances exactly one cell and byte.
replace('utils.c', '/* Return the index in the given text of the character that (when displayed)',
        '''static inline int column_step(const char *text, size_t *width)
{
\tunsigned char byte = *text;
\tif (byte >= 0x20 && byte <= 0x7e) {
\t\t(*width)++;
\t\treturn 1;
\t}
\treturn advance_over(text, width);
}

/* Return the index in the given text of the character that (when displayed)''')
replace('utils.c', 'advance_over(text, &width)', 'column_step(text, &width)')
replace('utils.c', 'advance_over(text, &span)', 'column_step(text, &span)')

# current_x counts actual bytes in the current line. Unlike a public
# wideness() limit, this span is safe to inspect four bytes at a time.
replace('utils.c', '#include "prototypes.h"', '#include "prototypes.h"\n#include "ascii_span.h"')
replace('utils.c', '''size_t wideness(const char *text, size_t count)
{
\tsize_t width = 0;''', '''static size_t width_from(const char *text, size_t count, size_t width)
{''')
replace('utils.c', '\tif (count == 0)\n\t\treturn 0;\n\n\twhile (*text)',
        '\tif (count == 0)\n\t\treturn width;\n\n\twhile (*text)')
replace('utils.c', '/* Return the number of columns that the given text occupies. */',
        '''size_t wideness(const char *text, size_t count)
{
\treturn width_from(text, count, 0);
}

/* Return the number of columns that the given text occupies. */''')
replace('utils.c', '\treturn wideness(openfile->current->data, openfile->current_x);',
        '''\tconst char *text = openfile->current->data;
\tsize_t bytes = openfile->current_x;
\tsize_t plain = x68_ascii_prefix(text, bytes);
\treturn width_from(text + plain, bytes - plain, plain);''')
replace('winio.c', '#ifdef ENABLE_UTF8\n\t\telse if (is_doublewidth(text))',
        '#if 1 /* Native CP932 double-width character. */\n\t\telse if (char_length(text) == 2)')
replace('winio.c', '\twhile (*text && (column < beyond || ZEROWIDTH_CHAR)) {',
        '\twhile (*text && (column < beyond || ZEROWIDTH_CHAR)) {\n'
        '\t\tif ((unsigned char)*text >= 0x80) {\n'
        '\t\t\tint length = char_length(text);\n'
        '\t\t\tfor (int j = 0; j < length; j++) converted[index++] = *text++;\n'
        '\t\t\tcolumn += length; continue;\n\t\t}')
replace('winio.c', '#else\n\t\tindex--;\n#endif',
        '#else\n\t\tindex = step_left(converted, index);\n'
        '\t\tif (char_length(converted + index) == 2) converted[index++] = \'[\';\n#endif')
replace('chars.c', '\treturn strncasecmp(s1, s2, n);',
        '\twhile (*s1 && *s2 && n > 0) {\n'
        '\t\tint a = char_length(s1), b = char_length(s2);\n'
        '\t\tint difference;\n'
        '\t\tif (a != b) return a - b;\n'
        '\t\tif (a == 2) difference = memcmp(s1, s2, 2);\n'
        '\t\telse difference = tolower((unsigned char)*s1) - tolower((unsigned char)*s2);\n'
        '\t\tif (difference) return difference;\n'
        '\t\ts1 += a; s2 += b; n--;\n\t}\n'
        '\treturn n == 0 ? 0 : (unsigned char)*s1 - (unsigned char)*s2;')
replace('files.c', 'O_WRONLY|O_CREAT', 'O_BINARY|O_WRONLY|O_CREAT')
replace('files.c', 'open(lockfilename, O_RDONLY)', 'open(lockfilename, O_RDONLY | O_BINARY)')

# Advisory locks: use a deterministic 17.3 name in the target directory.
replace('files.c', 'const char *locking_prefix = ".";\nconst char *locking_suffix = ".swp";',
        '/* Lock names are generated by x68_lock_name(). */')
replace('files.c', '''\tchar *namecopy = copy_of(filename);
\tchar *secondcopy = copy_of(filename);
\tsize_t locknamesize = strlen(filename) + strlen(locking_prefix) + strlen(locking_suffix) + 3;
\tchar *lockfilename = nmalloc(locknamesize);
\tstruct stat fileinfo;

\tsnprintf(lockfilename, locknamesize, "%s/%s%s%s", dirname(namecopy),
\t\t\t\tlocking_prefix, basename(secondcopy), locking_suffix);
\tfree(secondcopy);
\tfree(namecopy);''', '''\tchar *lockfilename = x68_lock_name(filename);
\tstruct stat fileinfo;

\tif (lockfilename == NULL)
\t\tdie(_("Out of memory"));''')
# The upstream writer is compiled out without Unix passwd/hostname APIs.
# Keep its on-disk format while providing Human68k process/user/machine data.
replace('files.c', '''#if defined(HAVE_PWD_H) && defined(HAVE_GETEUID)
\tpid_t mypid = getpid();
\tuid_t myuid = geteuid();
\tstruct passwd *mypwuid = getpwuid(myuid);
\tchar myhostname[32];''', '''\tunsigned long mypid = x68_process_id();
\tconst char *myuser = "Human68k";
\tconst char *myhostname = "X68000";''')
replace('files.c', '''\tif (mypwuid == NULL) {
\t\t/* TRANSLATORS: Keep the next seven messages at most 76 characters. */
\t\tstatusline(MILD, _("Couldn't determine my identity for lock file"));
\t\treturn FALSE;
\t}

\tif (gethostname(myhostname, 31) < 0 && errno != ENAMETOOLONG) {
\t\tstatusline(MILD, _("Couldn't determine hostname: %s"), strerror(errno));
\t\treturn FALSE;
\t} else
\t\tmyhostname[31] = '\\0';''', '\t/* Human68k has no Unix user/host database. */')
replace('files.c', 'strncpy(&lockdata[28], mypwuid->pw_name, 16);',
        'strncpy(&lockdata[28], myuser, 16);')
replace('files.c', '''\t}
#endif
\treturn TRUE;
}

/* First check if a lock file already exists.''', '''\t}
\treturn TRUE;
}

/* First check if a lock file already exists.''')
replace('files.c', 'if (fd > 0)\n\t\tfilestream = fdopen(fd, "wb");',
        'if (fd >= 0)\n\t\tfilestream = fdopen(fd, "wb");')
replace('files.c', 'if (fd > 0)\n\t\t\tclose(fd);', 'if (fd >= 0)\n\t\t\tclose(fd);')
# Human68k extensions are at most three bytes. Use a collision-safe suffix:
# foo.txt -> foo.txt~ is illegal, whereas foo_txt.bak is legal.
replace('files.c', 'backupname = nmalloc(strlen(realname) + 2);\n\t\tsprintf(backupname, "%s~", realname);',
        'backupname = x68_backup_name(realname);')
replace('files.c', '"nano.XXXXXX"', '"nanoXXXXXX"')
replace('chars.c', '\treturn (char *)strcasestr(haystack, needle);',
        '\tsize_t count = mbstrlen(needle);\n'
        '\twhile (*haystack) {\n'
        '\t\tif (!mbstrncasecmp(haystack, needle, count)) return (char *)haystack;\n'
        '\t\thaystack += char_length(haystack);\n\t}\n\treturn NULL;')
