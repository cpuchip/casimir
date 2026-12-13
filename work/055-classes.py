def _unimod(n,r):
    P=[[int(i==j) for j in range(n)] for i in range(n)]
    for _ in range(3*n):
        i,j=r.sample(range(n),2); k=r.choice([-2,-1,1,2]); P[i]=[P[i][t]+k*P[j][t] for t in range(n)]
    return P
CLASSES=[
 ('random -5..5', lambda n,r: [[r.randint(-5,5) for _ in range(n)] for _ in range(n)], 300, 1),
 ('random -2..2', lambda n,r: [[r.randint(-2,2) for _ in range(n)] for _ in range(n)], 200, 7),
 ('symmetric -5..5', lambda n,r: (lambda U: [[U[min(i,j)][max(i,j)] for j in range(n)] for i in range(n)])([[r.randint(-5,5) for _ in range(n)] for _ in range(n)]), 200, 7),
]
