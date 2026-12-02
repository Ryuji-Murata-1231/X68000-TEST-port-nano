"""Build a minimized DFA for the whole-word expressions in nano's C syntax.

The small ERE parser accepts only the regular constructs used by these rules.
Unsupported expressions stay on the normal regex path. No token list is copied
by hand, so spelling, alternatives and precedence follow the upstream file.
"""
from pathlib import Path
from collections import deque
import hashlib
import json
import sys

CLASSES = {
    'lower': set(range(97, 123)), 'upper': set(range(65, 91)),
    'digit': set(range(48, 58)),
}
CLASSES['alpha'] = CLASSES['lower'] | CLASSES['upper']
CLASSES['alnum'] = CLASSES['alpha'] | CLASSES['digit']
CLASSES['xdigit'] = CLASSES['digit'] | set(b'abcdefABCDEF')


class Parser:
    def __init__(self, text):
        self.text, self.pos = text, 0

    def expr(self):
        choices = [self.concat()]
        while self.pos < len(self.text) and self.text[self.pos] == '|':
            self.pos += 1
            choices.append(self.concat())
        return ('or', choices)

    def concat(self):
        nodes = []
        while self.pos < len(self.text) and self.text[self.pos] not in '|)':
            c = self.text[self.pos]
            self.pos += 1
            if c == '(':
                node = self.expr()
                if self.text[self.pos] != ')':
                    raise ValueError('group')
                self.pos += 1
            elif c == '[':
                chars = set()
                while self.pos < len(self.text) and self.text[self.pos] != ']':
                    if self.text.startswith('[:', self.pos):
                        end = self.text.index(':]', self.pos)
                        chars |= CLASSES[self.text[self.pos + 2:end]]
                        self.pos = end + 2
                    else:
                        c = self.text[self.pos]
                        if c in '^\\-':
                            raise ValueError('unsupported class')
                        chars.add(ord(c))
                        self.pos += 1
                if not chars or self.pos == len(self.text):
                    raise ValueError('class')
                self.pos += 1
                node = ('set', chars)
            else:
                if not (c.isascii() and (c.isalnum() or c == '_')):
                    raise ValueError('unsupported atom')
                node = ('set', {ord(c)})
            if self.pos < len(self.text) and self.text[self.pos] in '?*+':
                node = (self.text[self.pos], node)
                self.pos += 1
            nodes.append(node)
        return ('cat', nodes)


def build(source, target):
    data = source.read_bytes().replace(b'\r\n', b'\n')
    # Only the reviewed 9.3 rules get prerequisite filters. A changed upstream
    # file can still generate word DFAs, but other expressions fall back.
    reviewed = hashlib.sha256(data).hexdigest() == '8190e602dc27ac3adcb09610b582690557591afa80ad22426570418ccdfb0d97'
    patterns, trees, directives, category = [], [], [], ''
    for line in data.decode('ascii').splitlines():
        if line.startswith('# '):
            category = line
        if not line.startswith(('color ', 'icolor ')):
            continue
        first, last = line.index('"'), line.rindex('"')
        expressions = line[first + 1:last].split('" end="')
        for expr in expressions:
            kind = 0
            if expr.startswith('[[:<:]]') and expr.endswith('[[:>:]]'):
                body = expr[7:-7]
                try:
                    parser = Parser(body)
                    tree = parser.expr()
                    if parser.pos != len(body):
                        raise ValueError('trailing expression')
                except (ValueError, IndexError, KeyError):
                    pass
                else:
                    trees.append(tree)
                    kind = len(trees)
            elif expr == r'/\*':
                kind = 100
            elif expr == r'\*/':
                kind = 101
            elif expr == r'(^|[^\])$':
                kind = 102
            elif reviewed:
                if category.startswith('# Labels.'):
                    kind = -1
                elif category.startswith('# Single-quoted'):
                    kind = -2
                elif category.startswith('# GCC builtins.'):
                    kind = -3
                elif category.startswith('# Strings and names'):
                    kind = 105
                elif category.startswith('# Preprocessor'):
                    # These two anchored rules share a literal # and a list
                    # of directive names. The second also colors a bare #.
                    prefix = '^[[:blank:]]*#[[:blank:]]*'
                    if expr.startswith(prefix):
                        body = expr[len(prefix):]
                        boundary = '[[:>:]]'
                        bare_directive = boundary + '|$)'
                        if body.endswith(boundary):
                            body, kind = body[:-len(boundary)], 103
                        elif body.startswith('((') and body.endswith(bare_directive):
                            body, kind = body[1:-len(bare_directive)], 104
                        if kind:
                            parser = Parser(body)
                            tree = parser.expr()
                            if parser.pos != len(body):
                                raise ValueError('unfinished directive expression')
                            directives.append((kind, tree))
                elif category.startswith('# Comments.'):
                    kind = -6
                elif category.startswith('# Trailing whitespace.'):
                    kind = -7
            patterns.append((expr, kind))
    word_count = len(trees)
    directive_bits = {}
    for kind, tree in directives:
        directive_bits[kind] = 1 << len(trees)
        trees.append(tree)
    if word_count == 0 or len(trees) > 16:
        raise ValueError('word expression count')

    edges, accepts = [], {}
    def state():
        edges.append([])
        return len(edges) - 1
    def edge(a, chars, b):
        edges[a].append((chars, b))
    def nfa(node):
        a, b = state(), state()
        op, value = node
        if op == 'set':
            edge(a, frozenset(value), b)
        elif op == 'cat':
            prev = a
            for item in value:
                c, d = nfa(item)
                edge(prev, None, c)
                prev = d
            edge(prev, None, b)
        elif op == 'or':
            for item in value:
                c, d = nfa(item)
                edge(a, None, c)
                edge(d, None, b)
        else:
            c, d = nfa(value)
            edge(a, None, c)
            edge(d, None, b)
            if op in '?*':
                edge(a, None, b)
            if op in '*+':
                edge(d, None, c)
        return a, b
    root = state()
    for i, tree in enumerate(trees):
        a, b = nfa(tree)
        edge(root, None, a)
        accepts[b] = 1 << i
    def closure(items):
        result, todo = set(items), list(items)
        while todo:
            for chars, dest in edges[todo.pop()]:
                if chars is None and dest not in result:
                    result.add(dest)
                    todo.append(dest)
        return frozenset(result)
    sets = sorted({chars for row in edges for chars, _ in row if chars is not None}, key=lambda s: tuple(sorted(s)))
    groups, classes = {}, []
    for c in range(256):
        key = tuple(c in chars for chars in sets)
        if key not in groups:
            groups[key] = len(classes)
            classes.append(c)
    charmap = [groups[tuple(c in chars for chars in sets)] for c in range(256)]
    subsets = [frozenset(), closure([root])]
    ids = {s: i for i, s in enumerate(subsets)}
    transitions, masks = [], []
    todo = 0
    while todo < len(subsets):
        subset = subsets[todo]
        masks.append(sum(mask for n, mask in accepts.items() if n in subset))
        row = []
        for char in classes:
            dest = closure({d for n in subset for chars, d in edges[n] if chars is not None and char in chars})
            if dest not in ids:
                ids[dest] = len(subsets)
                subsets.append(dest)
            row.append(ids[dest])
        transitions.append(row)
        todo += 1
    # Moore refinement preserves accepted-rule masks, not just acceptance.
    partition = [0] * len(subsets)
    while True:
        keys, revised = {}, []
        for i, row in enumerate(transitions):
            key = (masks[i], tuple(partition[d] for d in row))
            revised.append(keys.setdefault(key, len(keys)))
        if revised == partition:
            break
        partition = revised
    reps = [partition.index(i) for i in range(max(partition) + 1)]
    rows = [[partition[d] for d in transitions[i]] for i in reps]
    final_masks = [masks[i] for i in reps]
    assert partition[0] == 0 and len(rows) < 65536
    text = '/* Generated C syntax DFA, derived from GNU nano c.nanorc. GPL-3.0-or-later. */\n'
    text += '#define X68_SYNTAX_REVIEWED %d\n' % reviewed
    text += '#define X68_SYNTAX_START %d\n#define X68_SYNTAX_WORDS %d\n' % (partition[1], word_count)
    text += '#define X68_DIRECTIVE_IF %d\n#define X68_DIRECTIVE_OTHER %d\n' % (
        directive_bits.get(103, 0), directive_bits.get(104, 0))
    text += '#define X68_SYNTAX_PATTERNS %d\n' % len(patterns)
    text += 'static const unsigned char x68_syntax_classes[256] = {' + ','.join(map(str, charmap)) + '};\n'
    word_chars = CLASSES['alnum'] | {ord('_')}
    text += 'static const unsigned char x68_word_byte[256] = {' + ','.join(
        '1' if c in word_chars else '0' for c in range(256)) + '};\n'
    text += 'static const unsigned short x68_syntax_accept[] = {' + ','.join(map(str, final_masks)) + '};\n'
    text += 'static const unsigned short x68_syntax_next[][%d] = {\n' % len(classes)
    text += ',\n'.join(' {' + ','.join(map(str, row)) + '}' for row in rows) + '\n};\n'
    text += 'static const struct {const char *pattern;int kind;} x68_syntax_patterns[] = {\n'
    text += ',\n'.join(' {%s,%d}' % (json.dumps(expr), kind) for expr, kind in patterns) + '\n};\n'
    target.write_text(text, encoding='ascii')
    print('C syntax DFA: %d word rules, %d directive rules, %d states, %d character classes' %
          (word_count, len(directives), len(rows), len(classes)))


if __name__ == '__main__':
    build(*map(Path, sys.argv[1:]))
