"""KnockSense - train and compare classifiers with 5-fold cross-validation."""
import numpy as np
from features import load_windows, features
from sklearn.model_selection import StratifiedKFold, cross_val_predict
from sklearn.preprocessing import StandardScaler
from sklearn.pipeline import make_pipeline
from sklearn.linear_model import LogisticRegression
from sklearn.neural_network import MLPClassifier
from sklearn.metrics import confusion_matrix, accuracy_score

DATA = '../data/'
# a few windows were removed because the capture was incomplete or mislabelled
Xk, Yk, _ = load_windows(DATA + 'train_knock.txt', drop={5, 65})
Xd, Yd, _ = load_windows(DATA + 'train_door.txt')
Xb, Yb, _ = load_windows(DATA + 'train_background.txt', drop={147, 157})
X = Xk + Xd + Xb
Y = np.array(Yk + Yd + Yb)
F = np.stack([features(v) for v in X])
print('samples per class', {c: int((Y == c).sum()) for c in 'kdb'})

cv = StratifiedKFold(5, shuffle=True, random_state=0)
models = [
    ('logistic regression', make_pipeline(StandardScaler(), LogisticRegression(max_iter=2000))),
    ('MLP 16 neurons', make_pipeline(StandardScaler(),
                                     MLPClassifier((16,), max_iter=3000, alpha=1e-2, random_state=0))),
]
for name, clf in models:
    pred = cross_val_predict(clf, F, Y, cv=cv)
    print(f'{name}: accuracy = {accuracy_score(Y, pred):.3f}')
    print(confusion_matrix(Y, pred, labels=list('kdb')))

np.save('features.npy', F)
np.save('labels.npy', Y)
