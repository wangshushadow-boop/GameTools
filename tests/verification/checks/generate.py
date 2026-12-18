"""用 Python 任意精度整数生成独立参考数据。"""
from argparse import ArgumentParser
from itertools import chain
from pathlib import Path
from random import Random

low, high = -(2**63), 2**63 - 1


def valid(point):
    return all(low <= v <= high for v in point)


def block(p, size):
    return tuple(x // size for x in p)


def split(size, p):
    if size <= 0:
        return ["S", size, *p, 0]
    return ["S", size, *p, 1, *block(p, size), *(v % size for v in p)]


def join(size, q, local):
    p = tuple(a * size + b for a, b in zip(q, local))
    args = ["J", size, *q, *local]
    if not valid(p) or not all(0 <= v < size for v in local):
        return args + [0]
    return args + [1, *p]


def update(size, cells):
    args = ["U", size, len(cells), *chain.from_iterable(cells)]
    if size <= 0:
        return args + [0]
    changed = {block(p, size) for p in cells}
    refresh = changed.copy()
    # 对原始格逐一平移六次再投影到块，避免使用被测实现的面标记计算。
    for p in cells:
        own = block(p, size)
        for axis in range(3):
            for step in (-1, 1):
                adjacent = list(p)
                adjacent[axis] += step
                neighbor = block(adjacent, size)
                if own != neighbor and not valid(adjacent):
                    return args + [0]
                refresh.add(neighbor)
    return args + [1, len(changed), *chain.from_iterable(sorted(changed)),
                   len(refresh), *chain.from_iterable(sorted(refresh))]


def samples():
    rng = Random(20261218)
    for size in [low, -1, 0]:
        yield split(size, (low, high, -1))
        yield join(size, (low, high, -1), (0, 0, 0))
        yield update(size, [])
        yield update(size, [(low, high, -1)])
    sizes = [1, 2, 3, 5, 7, 8, 15, 16, 17, 31, 255, 1024, 2**31 - 1, 2**32,
             2**53 + 1, 2**62 - 1, 2**62, 2**62 + 1, high - 1, high]
    sizes.extend(rng.randint(1, high) for _ in range(12))
    for size in sizes:
        yield update(size, [])
        values = [low, low + 1, -size - 1, -size, -size + 1, -1, 0, 1, size - 1,
                  size, min(size + 1, high), high - 1, high]
        for k, x in enumerate(values):
            yield split(size, (x, values[k - 1], values[k - 5]))
            for axis in range(3):
                p = [0, 0, 0]
                p[axis] = x
                yield update(size, [tuple(p)])
        for axis in range(3):
            for x in [low, high, low - 1, high + 1]:
                q, r = divmod(x, size)
                if low <= q <= high:
                    chunk, local = [0, 0, 0], [0, 0, 0]
                    chunk[axis], local[axis] = q, r
                    yield join(size, chunk, local)
            for bad in [-1, size]:
                local = [0, 0, 0]
                local[axis] = bad
                yield join(size, (0, 0, 0), local)
        for _ in range(10):
            point = tuple(rng.randint(low, high) for _ in range(3))
            yield split(size, point)
            local = tuple(rng.randrange(size) for _ in range(3))
            yield join(size, point, local)
            yield join(size, block(point, size), local)
        for _ in range(4):
            cells = [tuple(rng.choice(values[2:11]) for _ in range(3)) for _ in range(6)]
            cells.extend(cells[:2])
            yield update(size, cells)
            yield update(size, list(reversed(cells)))
        yield update(size, [(-1, 0, 1), (0, 0, 0), (high, 0, low)])

    # X 最快。检查线性索引本身，可表示范围不依赖整个块体积是否溢出。
    for size in [low, -1, 0]:
        yield ["I", size, 0, 0, 0, 0]
        yield ["C", size, 0, 0]
    for size in sizes + [2**21 - 1, 2**21, 2**21 + 1, 3037000499, 3037000500]:
        volume = size**3
        for i in sorted({low, -1, 0, 1, size - 1, size, high - 1, high,
                         min(high, volume - 1), min(high, volume)}):
            if 0 <= i < volume:
                yield ["C", size, i, 1, i % size, (i // size) % size, i // (size * size)]
            else:
                yield ["C", size, i, 0]
        points = [(0, 0, 0), (0, 0, 1), (0, 1, 0), (size - 1,) * 3,
                  (-1, 0, 0), (0, size, 0), (0, 0, size)]
        for i in [high - 1, high, high + 1, rng.randrange(min(high, volume))]:
            points.append((i % size, (i // size) % size, i // (size * size)))
        points.append(tuple(rng.randrange(size) for _ in range(3)))
        for p in points:
            if not valid(p):
                continue
            i = sum(v * size**axis for axis, v in enumerate(p))
            if all(0 <= v < size for v in p) and i <= high:
                yield ["I", size, *p, 1, i]
            else:
                yield ["I", size, *p, 0]


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="V1 对照数据的输出文件")
    output = parser.parse_args().output
    output.parent.mkdir(parents=True, exist_ok=True)
    with output.open("w", encoding="ascii") as out:
        for row in samples():
            print(*row, file=out)
