"""
results/summary.csv ve results/frag_timeline.csv dosyalarından grafik çizer.
Proje klasöründen çalıştırın:  python3 tools/plot.py
Çıktılar: results/comparison.png, results/frag_timeline.png
"""
import csv
from collections import defaultdict

import matplotlib
matplotlib.use("Agg")                      # pencere açmadan dosyaya çiz
import matplotlib.pyplot as plt

ALGORITHMS = ["First-Fit", "Best-Fit", "Worst-Fit", "Next-Fit"]
COLORS     = ["#4C72B0", "#55A868", "#C44E52", "#8172B2"]
PROFILES   = ["kucuk", "buyuk", "karisik"]
LABELS     = {"kucuk": "Küçük\n(1–50 KB)", "buyuk": "Büyük\n(50–300 KB)",
              "karisik": "Karışık\n(1–300 KB)"}

# (ölçüm sütunu, grafik başlığı)
METRICS = [
    ("failed",         "Başarısız tahsis (adet)"),
    ("avg_frag",       "Ortalama dış parçalanma (F)"),
    ("blocks_scanned", "Taranan blok (adet)"),
    ("time_ms",        "Çalışma süresi (ms)"),
]


def load_summary(path):
    """profil -> algoritma -> ölçüm -> değer listesi (seed başına bir değer)"""
    data = defaultdict(lambda: defaultdict(lambda: defaultdict(list)))
    with open(path, newline="") as f:
        for row in csv.DictReader(f):
            for key, _ in METRICS:
                data[row["profile"]][row["algorithm"]][key].append(float(row[key]))
    return data


def plot_comparison(data, out_path):
    fig, axes = plt.subplots(2, 2, figsize=(12, 8))
    width = 0.2
    x = range(len(PROFILES))

    for ax, (key, title) in zip(axes.flat, METRICS):
        for i, alg in enumerate(ALGORITHMS):
            means = [sum(data[p][alg][key]) / len(data[p][alg][key]) for p in PROFILES]
            positions = [xi + (i - 1.5) * width for xi in x]
            ax.bar(positions, means, width, label=alg, color=COLORS[i])
        ax.set_title(title)
        ax.set_xticks(list(x))
        ax.set_xticklabels([LABELS[p] for p in PROFILES])
        ax.grid(axis="y", alpha=0.3)
        ax.set_axisbelow(True)

    handles, labels = axes[0][0].get_legend_handles_labels()
    fig.legend(handles, labels, loc="lower center", ncol=4, frameon=False)
    fig.suptitle("Algoritma karşılaştırması (1024 KB bellek, 2000 işlem, 10 seed ortalaması)")
    fig.tight_layout(rect=(0, 0.05, 1, 1))
    fig.savefig(out_path, dpi=150)
    print("Yazildi:", out_path)


def plot_timeline(path, out_path, window=100):
    steps, series = [], {alg: [] for alg in ALGORITHMS}
    with open(path, newline="") as f:
        for row in csv.DictReader(f):
            steps.append(int(row["step"]))
            for alg in ALGORITHMS:
                series[alg].append(float(row[alg]))

    def moving_average(values):
        # Ani iniş çıkışları yumuşatmak için son 'window' değerin ortalaması
        out, total = [], 0.0
        for i, v in enumerate(values):
            total += v
            if i >= window:
                total -= values[i - window]
            out.append(total / min(i + 1, window))
        return out

    fig, ax = plt.subplots(figsize=(12, 5))
    for alg, color in zip(ALGORITHMS, COLORS):
        ax.plot(steps, moving_average(series[alg]), label=alg, color=color, linewidth=1.5)
    ax.set_xlabel("İşlem numarası")
    ax.set_ylabel(f"Dış parçalanma F ({window} işlemlik ortalama)")
    ax.set_title("Zaman içinde dış parçalanma (karışık profil, seed 1)")
    ax.set_ylim(0, 1)
    ax.grid(alpha=0.3)
    ax.legend()
    fig.tight_layout()
    fig.savefig(out_path, dpi=150)
    print("Yazildi:", out_path)


if __name__ == "__main__":
    plot_comparison(load_summary("results/summary.csv"), "results/comparison.png")
    plot_timeline("results/frag_timeline.csv", "results/frag_timeline.png")