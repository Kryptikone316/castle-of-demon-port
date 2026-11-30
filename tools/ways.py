#!/usr/bin/env python3
"""ways.py <reach output folder, or one of its graph files> [recipe]

Can every part of a stage be gone through both ways?  Reads the network a full
reach search kept (graph.bin) and joins its places by the square the knight
stands on.  Squares he can go between in both directions, by some way, form one
part; a stage that can be walked either way is one part.  Each step from one
part into another is a way with no way back, and all of them are listed, those
behind others too.  (A part of one or two squares is left out: with places that
look alike taken as one, the odd square is noise.)"""
import collections, struct, sys

def read(path):
    b = open(path, 'rb').read()
    n, = struct.unpack_from('<i', b, 0)
    at = [struct.unpack_from('<hh', b, 4 + 4 * i) for i in range(n)]
    e, = struct.unpack_from('<i', b, 4 + 4 * n)
    off = 8 + 4 * n
    return at, [struct.unpack_from('<ii', b, off + 8 * i) for i in range(e)]

def areas(recipe):
    if not recipe:
        return []
    out = []
    for line in open(recipe):
        w = line.split()
        if len(w) >= 5 and w[0] == 'area':
            out.append((len(out) + 1, *map(int, w[1:5])))
    return out

def parts(graph):
    """Tarjan's strongly connected parts, without recursion."""
    index, low, on, stack, out, i = {}, {}, set(), [], [], 0
    for root in graph:
        if root in index:
            continue
        work = [(root, iter(graph[root]))]
        index[root] = low[root] = i; i += 1; stack.append(root); on.add(root)
        while work:
            v, rest = work[-1]
            for w in rest:
                if w not in index:
                    index[w] = low[w] = i; i += 1; stack.append(w); on.add(w)
                    work.append((w, iter(graph[w])))
                    break
                if w in on:
                    low[v] = min(low[v], index[w])
            else:
                work.pop()
                if work:
                    low[work[-1][0]] = min(low[work[-1][0]], low[v])
                if low[v] == index[v]:
                    part = []
                    while True:
                        w = stack.pop(); on.discard(w); part.append(w)
                        if w == v:
                            break
                    out.append(part)
    return out

def main():
    folder = sys.argv[1]
    where = areas(sys.argv[2] if len(sys.argv) > 2 else None)
    at, moves = read(folder if folder.endswith('.bin') else folder + '/graph.bin')
    graph = collections.defaultdict(set)
    for a, b in moves:
        if at[a] != at[b]:
            graph[at[a]].add(at[b])
    for t in at:
        graph[t]

    def area(t):
        for n, x, y, w, h in where:
            if x <= t[0] < x + w and y <= t[1] < y + h:
                return 'area %d' % n
        return 'a border' if where else ''

    found = parts(graph)
    main_part = max(found, key=len)
    start = at[0]
    which = {t: k for k, p in enumerate(found) for t in p}
    big = [k for k, p in enumerate(found) if len(p) >= 3]
    print('%d squares stood on; the largest part freely gone about has %d of them%s'
          % (len(graph), len(main_part), '' if start in main_part else ' (NOT the part the stage starts in)'))
    others = sorted((k for k in big if found[k] is not main_part), key=lambda k: -len(found[k]))
    print('%d other parts of 3 squares or more' % len(others))
    # from each big part, the big parts it leads straight into (through any
    # number of the small ones between)
    exits = collections.defaultdict(dict)
    for k in big:
        seen, todo = set(), [(t, t) for t in found[k]]
        while todo:
            t, left_from = todo.pop()
            for w in graph[t]:
                j = which[w]
                if j == k:
                    continue
                if len(found[j]) >= 3:
                    exits[k].setdefault(j, (left_from if which[t] == k else left_from, w))
                elif w not in seen:
                    seen.add(w)
                    todo.append((w, t if which[t] == k else left_from))
    name = lambda k: 'MAIN' if found[k] is main_part else 'part %d' % (others.index(k) + 1)
    for k in [which[main_part[0]]] + others:
        p = found[k]
        xs, ys = [t[0] for t in p], [t[1] for t in p]
        print('%-8s %4d squares, x %d-%d y %d-%d  %s' % (name(k), len(p), min(xs), max(xs), min(ys), max(ys),
              ', '.join(sorted({area(t) for t in p}))))
        for j, (a, b) in sorted(exits[k].items(), key=lambda kv: name(kv[0])):
            print('             one way into %-8s from %d,%d to %d,%d' % (name(j), a[0], a[1], b[0], b[1]))
    return 1 if others else 0

if __name__ == '__main__':
    sys.exit(main())
