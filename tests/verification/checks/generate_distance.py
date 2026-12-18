"""所有输入用有限 binary64 位模式表示，比较时使用 Python 任意精度整数。"""
import struct
import sys
from collections import Counter
from functools import lru_cache
from random import Random


SIGN = 1 << 63
MAX = 0x7FEFFFFFFFFFFFFF
NORMAL = 1 << 52
ONE = 0x3FF0000000000000
ZERO = (0, 0, 0)
SEED = 20261218
rng = Random(SEED)


@lru_cache(maxsize=16384)
def units(bits):
    # double 仅用于读位和转换成分数。分母必为 2 的幂，以 2^-1074 为最小单位。
    value, = struct.unpack(">d", bits.to_bytes(8, "big"))
    numerator, denominator = value.as_integer_ratio()
    return numerator * ((1 << 1074) // denominator)


def squared(point, target):
    return sum((units(p) - units(t)) ** 2 for p, t in zip(point, target))


def radii(distance_squared):
    # 非负有限数的位模式单调递增。找最小可选半径，再测相邻 ULP 和最大值。
    lo, hi = 0, MAX + 1
    while lo < hi:
        mid = (lo + hi) // 2
        if units(mid) ** 2 >= distance_squared:
            hi = mid
        else:
            lo = mid + 1
    return sorted({r for r in (lo - 1, lo, lo + 1, MAX) if 0 <= r <= MAX})


def signed(bits):
    return bits | (SIGN if rng.getrandbits(1) else 0)


def point(limit=MAX):
    return tuple(signed(rng.randrange(limit + 1)) for _ in range(3))


def trials():
    yield "zero", ZERO, (SIGN, 0, SIGN), (0, 0, 1)
    yield "tiny_extra", ZERO, (ONE, 1, 0), (ONE, 0, 0)
    yield "edge_extra", ZERO, (MAX, 1, 0), (MAX, 0, 0)
    yield "both_out", ZERO, (MAX, 1, 0), (MAX, 0, 1)
    yield "over", (MAX, 0, 0), (SIGN | MAX, 0, 0), (SIGN | 1, 0, 0)
    yield "near_zero", (1, SIGN | 1, 1), ZERO, (2, SIGN | 1, 1)
    yield "norm_boundary", (NORMAL, 1, 0), (NORMAL - 1, 1, 0), (NORMAL + 1, 1, 0)
    yield "carry", (MAX, MAX, MAX), (MAX - 1, MAX - 2, MAX - 3), (MAX - 3, MAX - 1, MAX - 2)

    for _ in range(256):
        yield "random", point(), point(), point()
        yield "subnormal", point(NORMAL - 1), point(NORMAL - 1), point(NORMAL - 1)

        # 目标与两个候选都在很近的浮点格上，三轴尺度可以相差极大。
        t = tuple(signed(rng.randrange(8, MAX - 8)) for _ in range(3))
        a = tuple(c + rng.randrange(-7, 8) for c in t)
        b = tuple(c + rng.randrange(-7, 8) for c in t)
        yield "near_target", t, a, b

        # 在同一数量级取异号坐标，包含乘积上溢、下溢和跨分组进位。
        exponent = rng.choice([1, 2, 510, 511, 512, 1022, 1023, 1534, 1535, 2045, 2046,
                               rng.randint(1, 2046)])
        u = (exponent << 52) | rng.getrandbits(52)
        v = (exponent << 52) | rng.getrandbits(52)
        w = (exponent << 52) | rng.getrandbits(52)
        yield "opposite", (u, SIGN | v, w), (SIGN | v, w, SIGN | u), (SIGN | w, u, SIGN | v)

        # 非零目标完全相同的两个轴，置换后必须是真平局。
        yield "tie", (u, v, v), (u, w, v), (u, v, w)

        # 相同的主轴差配合非规格化扰动，较小 ID 的候选严格更远。
        large = (rng.randrange(1023, 2046) << 52) | rng.getrandbits(52)
        small = rng.randrange(1, NORMAL - 2)
        yield "tiny_delta", (v, small, w), (v, small + 1, SIGN | large), (v, small, SIGN | large)

        # 两个距离只差很小的交叉项，减法在 double 中会把它抹掉。
        yield "tiny_target", (small, w, v), (SIGN | large, w, v), (large, w, v)


def main(path):
    counts = Counter()
    with open(path, "w", encoding="ascii") as f:
        for kind, target, a, b in trials():
            da, db = squared(a, target), squared(b, target)
            nearest = min(da, db)
            for radius in radii(nearest):
                expected = (11 if da <= db else 22) if nearest <= units(radius) ** 2 else 0
                words = (*target, *a, *b, radius)
                print(kind, *(f"{bits:016x}" for bits in words), expected, file=f)
                counts[expected] += 1
    print(f"B1 exact seed={SEED} rows={sum(counts.values())} outcomes={dict(counts)}")


if __name__ == "__main__":
    main(sys.argv[1])
