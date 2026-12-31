import re, glob, matplotlib.pyplot as plt

def sec(txt, name):
    m = re.search(r"\[%s\](.*?)(?=\n\[|\Z)" % name, txt, re.S)
    if not m: return 0.0, 0.0, 0
    s = m.group(1)
    g = lambda k: float(re.search(k + r"=([\d.]+)", s).group(1))
    return g("avg_busy_dies"), g("avg_zones_per_win"), int(g("W"))

rows = []
for f in sorted(glob.glob("results/*.par")):
    tag, txt = f.split("/")[-1][:-4], open(f).read()
    c, z = sec(txt, "conv"), sec(txt, "zns")
    rows.append((tag, c[0], z[0], z[1], c[2], z[2]))
    print(f"{tag:12s} conv_dies={c[0]:.2f} zns_dies={z[0]:.2f} zns_zones/win={z[1]:.2f} Wconv={c[2]} Wzns={z[2]}")

n = [r[0] for r in rows]
fig, ax = plt.subplots(1, 2, figsize=(12, 4))
x = range(len(n))
ax[0].bar([i - 0.2 for i in x], [r[1] for r in rows], 0.4, label="conv ns")
ax[0].bar([i + 0.2 for i in x], [r[2] for r in rows], 0.4, label="zns ns")
ax[0].set_title("Avg busy dies (of 8)"); ax[0].legend()
ax[1].bar(n, [r[3] for r in rows]); ax[1].set_title("ZNS distinct zones per 256 writes")
for a in ax: a.set_xticks(list(x)); a.set_xticklabels(n, rotation=45)
plt.tight_layout(); plt.savefig("results/parallelism.png")
