# nan_math.py -- dari dua upload yang tercatat di debug.log_* (prog 70):
#   #18 WVP bersih + World, #22 WVP ber-NaN
# hitung P*V = WVP * World^-1 dan periksa di mana NaN-nya berada.
# Semua angka dibaca apa adanya: urutan 16 float = column-major, seperti yang
# dikirim ke glUniformMatrix4fv.

def mat(v):  # 16 float column-major -> baris (list of rows)
    return [[v[c * 4 + r] for c in range(4)] for r in range(4)]

def mul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(4)) for j in range(4)] for i in range(4)]

def det3(m):
    return (m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1])
            - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0])
            + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]))

def inv_affine(m):
    """Inverse of a 4x4 whose last row is (0,0,0,1): 3x3 inverse + translation."""
    r = [[m[i][j] for j in range(3)] for i in range(3)]
    d = det3(r)
    if d == 0:
        return None, 0.0
    # adjugate / det
    inv = [[0.0] * 3 for _ in range(3)]
    for i in range(3):
        for j in range(3):
            a = [[r[x][y] for y in range(3) if y != j] for x in range(3) if x != i]
            cof = a[0][0] * a[1][1] - a[0][1] * a[1][0]
            inv[j][i] = ((-1) ** (i + j)) * cof / d
    t = [m[0][3], m[1][3], m[2][3]]
    out = [[0.0] * 4 for _ in range(4)]
    for i in range(3):
        for j in range(3):
            out[i][j] = inv[i][j]
        out[i][3] = -sum(inv[i][k] * t[k] for k in range(3))
    out[3][3] = 1.0
    return out, d

def show(tag, m):
    print(tag)
    for row in m:
        print('   ', ' '.join(f'{x:12.5g}' for x in row))

# --- frame #18, prog 70, semua bersih -------------------------------------
wvp_ok = [454, -122, 214, 214,
          71.7, 1.11e3, 22.6, 22.6,
          313, -20.9, -315, -314,
          -1.16e3, 2.62e3, 2.45e3, 2.6e3]
world_ok = [-348, -61.1, 142, 0,
            -53, 425, 53, 0,
            -147, 25.3, -350, 0,
            9.05e4, 949, -224, 1]

# --- frame #22, prog 70, baris x/y NaN ------------------------------------
wvp_nan = [float('nan'), float('nan'), -251.938, -251.184,
           float('nan'), float('nan'), -164.526, -164.033,
           float('nan'), float('nan'), -0.0382915, -0.0381768,
           float('nan'), float('nan'), 1031.82, 1627.83]
world_nan = [5.36e-5, 0, -300, 0,
             0, 300, 0, 0,
             300, 0, 5.36e-5, 0,
             1.35e4, 8.6, 1.08e4, 1]

for name, wvp, world in (('#18 clean', wvp_ok, world_ok), ('#22 NaN', wvp_nan, world_nan)):
    W = mat(world)
    M = mat(wvp)
    Wi, d = inv_affine(W)
    print(f'== {name}: World det = {d:.6g}')
    if Wi is None:
        print('   World singular: an inverse here would give inf/NaN')
        continue
    PV = mul(M, Wi)
    show('   P*V = WVP * World^-1:', PV)
    # which rows carry NaN?
    for i, row in enumerate(PV):
        n = sum(1 for x in row if x != x)
        print(f'   row {i}: {n}/4 NaN')
