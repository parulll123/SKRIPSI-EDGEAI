"""
K-Means Anomaly Detection - Training Script
Data: Getaran Normal MPU6050 (mm/s)
Sample interval: 100ms
"""

import pandas as pd
import numpy as np
from sklearn.cluster import KMeans
from sklearn.preprocessing import StandardScaler
from sklearn.metrics import silhouette_score, pairwise_distances_argmin_min
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
import json
import warnings
warnings.filterwarnings('ignore')

# ─── 1. LOAD DATA ─────────────────────────────────────────────────────────────
CSV_PATH = "1782113107730_06_data_getaran_mpu6050_mm_s.csv"

df = pd.read_csv(CSV_PATH)
print(f"Total sampel: {len(df)}")
print(f"Kolom: {df.columns.tolist()}")

features = ['vx_mm_s', 'vy_mm_s', 'vz_mm_s', 'v_total_mm_s', 'v_rms_mm_s']
X = df[features].values
print(f"\nFitur yang dipakai: {features}")
print(pd.DataFrame(X, columns=features).describe().round(3))

# ─── 2. STANDARDSCALER ────────────────────────────────────────────────────────
scaler = StandardScaler()
X_scaled = scaler.fit_transform(X)
print("\n[Scaler] mean :", scaler.mean_.round(6).tolist())
print("[Scaler] std  :", scaler.scale_.round(6).tolist())

# ─── 3. CARI K OPTIMAL (Elbow + Silhouette) ───────────────────────────────────
print("\n=== Mencari K Optimal ===")
K_range = range(2, 9)
inertias, sil_scores = [], []

for k in K_range:
    km = KMeans(n_clusters=k, random_state=42, n_init=10)
    labels = km.fit_predict(X_scaled)
    inertias.append(km.inertia_)
    sil = silhouette_score(X_scaled, labels, sample_size=5000, random_state=42)
    sil_scores.append(sil)
    print(f"  K={k} | Inertia={km.inertia_:.1f} | Silhouette={sil:.4f}")

best_k = list(K_range)[np.argmax(sil_scores)]
print(f"\n→ Best K = {best_k} (Silhouette tertinggi: {max(sil_scores):.4f})")

# ─── 4. TRAINING FINAL MODEL ──────────────────────────────────────────────────
print(f"\n=== Training K-Means K={best_k} ===")
km_final = KMeans(n_clusters=best_k, random_state=42, n_init=10)
labels = km_final.fit_predict(X_scaled)

# Distribusi per cluster
for k in range(best_k):
    n = (labels == k).sum()
    print(f"  Cluster {k}: {n} sampel ({100*n/len(labels):.1f}%)")

# ─── 5. HITUNG THRESHOLD ANOMALI ──────────────────────────────────────────────
_, distances = pairwise_distances_argmin_min(X_scaled, km_final.cluster_centers_)

threshold_p90 = np.percentile(distances, 90)
threshold_p95 = np.percentile(distances, 95)
threshold_p99 = np.percentile(distances, 99)
threshold_max = distances.max()

print(f"\n=== Threshold Jarak (Euclidean, scaled space) ===")
print(f"  P90 (sangat sensitif) : {threshold_p90:.4f}")
print(f"  P95 (sensitif)        : {threshold_p95:.4f}")
print(f"  P99 (toleran)         : {threshold_p99:.4f}")
print(f"  Max                   : {threshold_max:.4f}")
print(f"\n→ Rekomendasi: gunakan P95 = {threshold_p95:.4f}")

# ─── 6. SIMPAN MODEL KE JSON ──────────────────────────────────────────────────
model = {
    "features": features,
    "K": best_k,
    "scaler_mean": scaler.mean_.tolist(),
    "scaler_std": scaler.scale_.tolist(),
    "centroids": km_final.cluster_centers_.tolist(),
    "threshold_p90": float(threshold_p90),
    "threshold_p95": float(threshold_p95),
    "threshold_p99": float(threshold_p99),
    "threshold_max": float(threshold_max),
    "note": "Gunakan threshold_p95 untuk sensitif, threshold_p99 untuk toleran"
}

with open("kmeans_model.json", "w") as f:
    json.dump(model, f, indent=2)
print("\n[Saved] kmeans_model.json")

# ─── 7. VISUALISASI ───────────────────────────────────────────────────────────
colors = ['#2196F3', '#4CAF50', '#FF9800', '#E91E63', '#9C27B0']
fig, axes = plt.subplots(2, 2, figsize=(13, 9))
fig.suptitle('K-Means Anomaly Detection — Data Getaran Normal MPU6050', fontsize=14, fontweight='bold')

# Plot 1: Cluster scatter
ax = axes[0, 0]
for k in range(best_k):
    mask = labels == k
    ax.scatter(X[mask, 3], X[mask, 4], s=1, alpha=0.3, color=colors[k], label=f'Cluster {k}')
ax.set_xlabel('v_total (mm/s)')
ax.set_ylabel('v_rms (mm/s)')
ax.set_title('Distribusi Cluster (v_total vs v_rms)')
ax.legend(markerscale=6)

# Plot 2: Histogram jarak
ax = axes[0, 1]
ax.hist(distances, bins=100, color='#607D8B', alpha=0.7, edgecolor='none')
ax.axvline(threshold_p95, color='orange', lw=2, ls='--', label=f'P95={threshold_p95:.2f}')
ax.axvline(threshold_p99, color='red',    lw=2, ls='--', label=f'P99={threshold_p99:.2f}')
ax.set_xlabel('Jarak ke Centroid Terdekat')
ax.set_ylabel('Frekuensi')
ax.set_title('Distribusi Jarak (Dasar Threshold Anomali)')
ax.legend()

# Plot 3: Time series jarak
ax = axes[1, 0]
n_show = 2000
idx = np.arange(n_show)
ax.plot(idx, distances[:n_show], color='#607D8B', lw=0.6, alpha=0.8)
ax.axhline(threshold_p95, color='orange', lw=1.5, ls='--', label=f'Threshold P95={threshold_p95:.2f}')
ax.fill_between(idx, threshold_p95, distances[:n_show],
                where=distances[:n_show] > threshold_p95,
                color='red', alpha=0.4, label='Anomali (>P95)')
ax.set_xlabel('Sample Index')
ax.set_ylabel('Jarak ke Centroid')
ax.set_title('Jarak per Sample (2000 pertama)')
ax.legend()

# Plot 4: Elbow
ax = axes[1, 1]
ax.plot(list(K_range), inertias, 'o-', color='#9C27B0', lw=2)
ax.axvline(best_k, color='green', lw=2, ls='--', label=f'K={best_k} (dipilih)')
ax.set_xlabel('Jumlah Cluster K')
ax.set_ylabel('Inertia (WCSS)')
ax.set_title('Elbow Method — Pilih K Optimal')
ax.legend()

plt.tight_layout()
plt.savefig("kmeans_analysis.png", dpi=150, bbox_inches='tight')
print("[Saved] kmeans_analysis.png")

# ─── 8. EXPORT PARAMETER KE FORMAT ARDUINO (C array) ─────────────────────────
print("\n=== Copy-paste ke Arduino .ino ===")
print(f"const int N_CLUSTERS = {best_k};")
print(f"\nconst float SCALER_MEAN[{len(features)}] = {{")
for i, (f, m) in enumerate(zip(features, scaler.mean_)):
    print(f"  {m:.7f}f,  // {f}")
print("};")
print(f"\nconst float SCALER_STD[{len(features)}] = {{")
for i, (f, s) in enumerate(zip(features, scaler.scale_)):
    print(f"  {s:.7f}f,  // {f}")
print("};")
print(f"\nconst float CENTROIDS[{best_k}][{len(features)}] = {{")
for k, c in enumerate(km_final.cluster_centers_):
    vals = ", ".join([f"{v:.5f}f" for v in c])
    print(f"  {{{vals}}},  // Cluster {k}")
print("};")
print(f"\nconst float THRESHOLD = {threshold_p95:.4f}f;  // P95")

print("\n=== SELESAI ===")