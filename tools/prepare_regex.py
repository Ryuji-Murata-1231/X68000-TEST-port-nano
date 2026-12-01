"""Copy Newlib POSIX sources; skip unreachable NFA states in step()."""
from pathlib import Path
import shutil
import sys

source, output = map(Path, sys.argv[1:])
output.mkdir(parents=True, exist_ok=True)
for path in source.iterdir():
    if path.is_file():
        shutil.copy2(path, output / path.name)
path = output / 'engine.c'
text = path.read_text()
old = '\tfor (pc = start, INIT(here, pc); pc != stop; pc++, INC(here)) {\n\t\ts = g->strip[pc];'
new = '''\tfor (pc = start, INIT(here, pc); pc != stop; pc++, INC(here)) {
#ifdef LNAMES
        /* Large state sets are aligned and padded to four bytes. Skip a
           block only when neither input nor epsilon closure can reach it. */
        while (!(pc & 3) && stop - pc >= 4 &&
               *(const unsigned long *)(bef + pc) == 0 &&
               *(const unsigned long *)(aft + pc) == 0) {
            pc += 4;
            INIT(here, pc);
        }
        if (pc == stop) break;
#endif
        /* Every transition reads its source from bef or aft. An unreachable
           state cannot consume input, propagate epsilon edges, or loop back.
           Test at visit time: an earlier edge can activate a later state. */
        if (!ISSTATEIN(bef, here) && !ISSTATEIN(aft, here))
            continue;
\t\ts = g->strip[pc];'''
assert text.count(old) == 1
text = text.replace(old, new)
old = '\tchar *coldp;\t\t/* last p after which no match was underway */'
assert text.count(old) == 1
text = text.replace(old, old + '\n\tint word_start = (OP(m->g->strip[startst]) == OBOW);')
old = '\tcoldp = NULL;\n\tfor (;;) {\n\t\t/* next character */'
new = '''\tcoldp = NULL;
\tfor (;;) {
        /* A leading word-boundary opcode cannot start at punctuation or
           within a word. When no match is in flight, skip those positions
           without stepping the complete keyword-alternation NFA. */
        if (word_start && EQ(st, fresh)) {
            while (p < stop && (!ISWORD(*p) ||
                   (p == m->beginp ? (m->eflags & REG_NOTBOL) : ISWORD(*(p-1)))))
                p++;
            c = (p == m->beginp) ? OUT : *(p-1);
        }
\t\t/* next character */'''
assert text.count(old) == 1
path.write_text(text.replace(old, new))
path = output / 'regexec.c'
text = path.read_text()
assert text.count('malloc((nv)*(m)->g->nstates)') == 1
assert text.count('m->vn++ * m->g->nstates') == 1
text = text.replace('malloc((nv)*(m)->g->nstates)',
                    'malloc((nv)*(((m)->g->nstates+3)&~3))')
text = text.replace('m->vn++ * m->g->nstates',
                    'm->vn++ * ((m->g->nstates+3)&~3)')
path.write_text(text)
