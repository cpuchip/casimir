from fractions import Fraction as F
def unimod(n, r):
    P = [[int(i == j) for j in range(n)] for i in range(n)]
    for _ in range(3 * n):
        i, j = r.sample(range(n), 2); k = r.choice([-2, -1, 1, 2]); P[i] = [P[i][t] + k * P[j][t] for t in range(n)]
    return P
def inv(P):
    n = len(P); M = [[F(x) for x in row] + [F(int(i == j)) for j in range(n)] for i, row in enumerate(P)]
    for c in range(n):
        p = next(i for i in range(c, n) if M[i][c]); M[c], M[p] = M[p], M[c]
        k = M[c][c]; M[c] = [x / k for x in M[c]]
        for i in range(n):
            if i != c and M[i][c]:
                f = M[i][c]; M[i] = [a - f * b for a, b in zip(M[i], M[c])]
    return [row[n:] for row in M]
def mul(A, B):
    return [[sum(A[i][k] * B[k][j] for k in range(len(B))) for j in range(len(B[0]))] for i in range(len(A))]
def conj(B, r):
    n = len(B); P = unimod(n, r); M = mul(mul(P, B), inv(P))
    assert all(x.denominator == 1 for row in M for x in row)
    return [[int(x) for x in row] for row in M]
def blockdiag(bs):
    n = sum(len(b) for b in bs); M = [[0] * n for _ in range(n)]; o = 0
    for b in bs:
        for i in range(len(b)):
            for j in range(len(b)): M[o + i][o + j] = b[i][j]
        o += len(b)
    return M
def jordan(n, r):
    # blocks with eigenvalues -3..3, sizes summing to n, at least one block of size >= 2
    sizes = []
    while sum(sizes) < n: sizes.append(r.randint(1, n - sum(sizes)))
    if max(sizes) < 2 and n > 1: sizes = [2] + [1] * (n - 2)
    bs = []
    for s in sizes:
        l = r.randint(-3, 3); bs.append([[l if i == j else (1 if j == i + 1 else 0) for j in range(s)] for i in range(s)])
    return conj(blockdiag(bs), r)
def compan(n, r):
    # a 2x2 companion block x^2+b x+c with no rational root, beside rational or another block
    bs = []; left = n
    while left:
        if left >= 2 and r.random() < 0.7:
            while True:
                b, c = r.randint(-4, 4), r.randint(-4, 4)
                d = b * b - 4 * c
                if d < 0 or int(d ** 0.5) ** 2 != d: break
            bs.append([[0, -c], [1, -b]]); left -= 2
        else:
            bs.append([[r.randint(-3, 3)]]); left -= 1
    return conj(blockdiag(bs), r)
def cubic_comp(n, r):
    # a 3x3 companion of x^3 + a x^2 + b x + c (n >= 3), plus a rational for n = 4
    a, b, c = r.randint(-3, 3), r.randint(-3, 3), r.choice([-3, -2, -1, 1, 2, 3])
    bs = [[[0, 0, -c], [1, 0, -b], [0, 1, -a]]] + [[[r.randint(-3, 3)]]] * (n - 3)
    return conj(blockdiag(bs), r)
def pdp(n, r):
    return conj([[r.randint(-4, 4) if i == j else 0 for j in range(n)] for i in range(n)], r)
def sing(n, r):
    # eigenvalue 0: a random matrix with one row the sum of two others (n >= 3) or a multiple (n = 2)
    M = [[r.randint(-3, 3) for _ in range(n)] for _ in range(n)]
    M[-1] = [M[0][j] * r.choice([-1, 1, 2]) + (M[1][j] if n > 2 else 0) for j in range(n)]
    return M
CLASSES = [
    ('random -5..5', lambda n, r: [[r.randint(-5, 5) for _ in range(n)] for _ in range(n)], range(2, 5)),
    ('random -2..2', lambda n, r: [[r.randint(-2, 2) for _ in range(n)] for _ in range(n)], range(2, 5)),
    ('symmetric -5..5', lambda n, r: (lambda U: [[U[min(i, j)][max(i, j)] for j in range(n)] for i in range(n)])(
        [[r.randint(-5, 5) for _ in range(n)] for _ in range(n)]), range(2, 5)),
    ('triangular -5..5', lambda n, r: [[r.randint(-5, 5) if j >= i else 0 for j in range(n)] for i in range(n)], range(2, 5)),
    ('P D P^-1, D -4..4', pdp, range(2, 5)),
    ('P J P^-1, Jordan', jordan, range(2, 5)),
    ('quadratic companions', compan, range(2, 5)),
    ('cubic companion', cubic_comp, range(3, 5)),
    ('eigenvalue 0', sing, range(2, 5)),
]
def text(M): return '[' + ','.join('[' + ','.join(str(x) for x in row) + ']' for row in M) + ']'
