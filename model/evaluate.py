"""KnockSense - evaluate the on-device model on a separate test day and compare it
with a simple threshold detector (as requested by the module leader).

Test files contain 'R,true_label,predicted_class,probability,peak,id' lines printed
by the door node while the actions were performed.
"""
import json
import numpy as np
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from features import load_windows, features
from sklearn.metrics import confusion_matrix, precision_recall_fscore_support, accuracy_score

DATA = '../data/'; OUT = '../results/'
LABELS = {'k': 'knock', 'd': 'door', 'b': 'background'}
TO_CODE = {'knock': 'k', 'door': 'd', 'background': 'b'}


def read_results(path, drop=()):
    rows = []
    for line in open(path).read().splitlines():
        if line.startswith('R,'):
            p = line.split(','); n = int(p[5])
            if n not in drop:
                rows.append((p[1], TO_CODE[p[2]], float(p[3]), float(p[4]), n))
    return rows


T = (read_results(DATA + 'test_knock.txt') + read_results(DATA + 'test_door.txt')
     + read_results(DATA + 'test_background.txt', drop={135, 174}))
y = np.array([r[0] for r in T])        # true action
p = np.array([r[1] for r in T])        # model prediction (on the Arduino)
peak = np.array([r[3] for r in T])     # peak vibration of the event

# Threshold baseline: "knock if peak > T", with T chosen on the TRAINING data only
Xk, _, _ = load_windows(DATA + 'train_knock.txt', drop={5, 65})
Xd, _, _ = load_windows(DATA + 'train_door.txt')
Xb, _, _ = load_windows(DATA + 'train_background.txt', drop={147, 157})
tr_peak = np.array([features(v)[0] for v in Xk + Xd + Xb])
tr_y = np.array(['k'] * len(Xk) + ['d'] * len(Xd) + ['b'] * len(Xb))
best_f1, TH = 0, 0
for t in np.arange(2, 40, 0.25):
    _, _, f, _ = precision_recall_fscore_support(tr_y == 'k', tr_peak > t, average='binary', zero_division=0)
    if f > best_f1:
        best_f1, TH = f, t
print('Threshold chosen on training data: peak > %.2f m/s2 (train F1 %.2f)' % (TH, best_f1))


def knock_metrics(true_k, pred_k):
    pr, rc, f, _ = precision_recall_fscore_support(true_k, pred_k, average='binary', zero_division=0)
    cm = confusion_matrix(true_k, pred_k, labels=[True, False])
    return dict(precision=pr, recall=rc, f1=f, accuracy=accuracy_score(true_k, pred_k),
                detected=int(cm[0, 0]), missed=int(cm[0, 1]), false_alarms=int(cm[1, 0]))


results = {'threshold': TH}
for name, mask in [('all_events', np.ones(len(y), bool)), ('clear_impacts', peak >= 3)]:
    yy, pp, mm = y[mask], p[mask], peak[mask]
    results[name] = {
        'n': int(mask.sum()),
        'n_per_class': {LABELS[c]: int((yy == c).sum()) for c in 'kdb'},
        'model_3class_accuracy': accuracy_score(yy, pp),
        'model_confusion_matrix': confusion_matrix(yy, pp, labels=list('kdb')).tolist(),
        'model_knock': knock_metrics(yy == 'k', pp == 'k'),
        'threshold_knock': knock_metrics(yy == 'k', mm > TH),
    }
json.dump(results, open(OUT + 'results.json', 'w'), indent=1)
print(json.dumps(results, indent=1))

# ---------- charts
lab = ['knock', 'door', 'background']
for name, title, fname in [('all_events', 'all events', 'confusion_matrix_all.png'),
                           ('clear_impacts', 'clear impacts, peak ≥ 3 m/s²', 'confusion_matrix_clear_impacts.png')]:
    cm = np.array(results[name]['model_confusion_matrix'])
    fig, ax = plt.subplots(figsize=(4.6, 4))
    ax.imshow(cm, cmap='Blues')
    for i in range(3):
        for j in range(3):
            ax.text(j, i, cm[i, j], ha='center', va='center', fontsize=12,
                    color='white' if cm[i, j] > cm.max() / 2 else 'black')
    ax.set_xticks(range(3), lab); ax.set_yticks(range(3), lab)
    ax.set_xlabel('Model prediction'); ax.set_ylabel('Actual action')
    ax.set_title('Confusion matrix (%s)\naccuracy %.0f%%' % (title, 100 * results[name]['model_3class_accuracy']), fontsize=10)
    fig.tight_layout(); fig.savefig(OUT + fname, dpi=150); plt.close(fig)

# model vs threshold
fig, ax = plt.subplots(figsize=(7, 3.8))
metrics, names = ['precision', 'recall', 'f1'], ['Precision', 'Recall', 'F1']
bars = [('Edge AI model · all', results['all_events']['model_knock']),
        ('Threshold · all', results['all_events']['threshold_knock']),
        ('Edge AI model · clear', results['clear_impacts']['model_knock']),
        ('Threshold · clear', results['clear_impacts']['threshold_knock'])]
colors = ['#185FA5', '#B4B2A9', '#378ADD', '#5F5E5A']
x, w = np.arange(3), 0.2
for i, (n, v) in enumerate(bars):
    vals = [v[m] for m in metrics]
    b = ax.bar(x + (i - 1.5) * w, vals, w, label=n, color=colors[i])
    for rect, val in zip(b, vals):
        ax.text(rect.get_x() + rect.get_width() / 2, val + 0.01, '%.2f' % val, ha='center', fontsize=7)
ax.set_xticks(x, names); ax.set_ylim(0, 1.1); ax.set_ylabel('Score')
ax.set_title('Knock detection: Edge AI model vs threshold (peak > %.1f m/s²)' % TH, fontsize=10)
ax.legend(fontsize=7, ncol=2, loc='lower center', bbox_to_anchor=(0.5, -0.35))
ax.spines[['top', 'right']].set_visible(False)
fig.tight_layout(); fig.savefig(OUT + 'model_vs_threshold.png', dpi=150); plt.close(fig)

# peak distribution per class with the threshold
rng = np.random.default_rng(0)
fig, ax = plt.subplots(figsize=(6.5, 3.6))
for c, col in zip('kdb', ['#D85A30', '#185FA5', '#888780']):
    ax.scatter(peak[y == c], rng.uniform(-0.25, 0.25, (y == c).sum()) + 'kdb'.index(c), s=14, color=col, alpha=0.8)
ax.axvline(TH, color='k', ls='--', lw=1)
ax.text(TH * 1.05, 1.5, 'threshold\n%.1f m/s²' % TH, fontsize=8, va='center')
ax.set_yticks([0, 1, 2], lab); ax.set_xscale('log'); ax.set_xlabel('Peak vibration (m/s², log scale)')
ax.set_title('Peak alone cannot separate knocks from door movements', fontsize=10)
ax.spines[['top', 'right']].set_visible(False)
fig.tight_layout(); fig.savefig(OUT + 'peak_by_class.png', dpi=150); plt.close(fig)

# example signals
fig, axs = plt.subplots(1, 3, figsize=(9, 2.8), sharey=True)
t = np.arange(200) / 200
for ax, (X, title) in zip(axs, [(Xk, 'Knock'), (Xd, 'Door'), (Xb, 'Background')]):
    v = X[len(X) // 2]
    d = np.abs(v - v[:30].mean(0)).sum(1)
    ax.plot(t, d, lw=0.8, color='#185FA5'); ax.set_title(title, fontsize=10); ax.set_xlabel('Time (s)')
    ax.axhline(1.5, color='#D85A30', lw=0.6, ls='--'); ax.spines[['top', 'right']].set_visible(False)
axs[0].set_ylabel('|acceleration − rest| (m/s²)')
fig.tight_layout(); fig.savefig(OUT + 'signal_examples.png', dpi=150); plt.close(fig)
