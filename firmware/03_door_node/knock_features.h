// KnockSense feature extraction (identical to the Python training code)
#pragma once
#include <math.h>
#define KS_FS 200
#define KS_WINDOW 200
#define KS_PRE 40

// v: window [KS_WINDOW][3], oldest sample first
static void ks_features(const float v[][3], float *f) {
  float base[3] = {0, 0, 0};
  for (int i = 0; i < 30; i++) for (int a = 0; a < 3; a++) base[a] += v[i][a];
  for (int a = 0; a < 3; a++) base[a] /= 30.0f;
  static float m[KS_WINDOW];
  float sum[3] = {0,0,0}, sum2[3] = {0,0,0}, amax[3] = {0,0,0};
  float mmax = 0, msum = 0, msum2 = 0, pend = 0, etot = 0, etemp = 0;
  int nAbove = 0, first = -1, last = -1;
  for (int i = 0; i < KS_WINDOW; i++) {
    float s = 0;
    for (int a = 0; a < 3; a++) {
      float d = v[i][a] - base[a];
      s += fabsf(d); sum[a] += d; sum2[a] += d * d;
      if (fabsf(d) > amax[a]) amax[a] = fabsf(d);
      if (i > 0) pend += fabsf(d - (v[i-1][a] - base[a]));
    }
    m[i] = s; msum += s; msum2 += s * s; if (s > mmax) mmax = s;
    etot += s * s; if (i >= KS_PRE && i < KS_PRE + 40) etemp += s * s;
    if (s > 1.5f) { nAbove++; if (first < 0) first = i; last = i; }
  }
  float n = KS_WINDOW, mmean = msum / n;
  int k = 0;
  f[k++] = mmax; f[k++] = mmean; f[k++] = sqrtf(fmaxf(msum2 / n - mmean * mmean, 0));
  float stdv[3];
  for (int a = 0; a < 3; a++) {
    float mu = sum[a] / n; stdv[a] = sqrtf(fmaxf(sum2[a] / n - mu * mu, 0));
    f[k++] = stdv[a]; f[k++] = amax[a];
  }
  int peaks = 0, lastp = -100;
  for (int i = 1; i < KS_WINDOW - 1; i++)
    if (m[i] > 3.0f && m[i] >= m[i-1] && m[i] >= m[i+1] && i - lastp > 12) { peaks++; lastp = i; }
  f[k++] = peaks;
  f[k++] = (nAbove ? (last - first) : 0) / (float)KS_FS;
  f[k++] = nAbove / (float)KS_FS;
  int ax = 0; if (stdv[1] > stdv[ax]) ax = 1; if (stdv[2] > stdv[ax]) ax = 2;
  float mu = sum[ax] / n; int zc = 0;
  for (int i = 0; i < KS_WINDOW - 1; i++) {
    float s0 = v[i][ax] - base[ax] - mu, s1 = v[i+1][ax] - base[ax] - mu;
    if (s0 * s1 < 0) zc++;
  }
  f[k++] = zc;
  f[k++] = etemp / (etot + 1e-6f);
  float tilt = 0;
  for (int a = 0; a < 3; a++) { float e = 0; for (int i = KS_WINDOW - 30; i < KS_WINDOW; i++) e += v[i][a]; tilt += fabsf(e / 30.0f - base[a]); }
  f[k++] = tilt;
  f[k++] = pend / (KS_WINDOW - 1);
}

// Neural network: returns the class index and fills the probabilities
template <int NF, int NH, int NC>
static int ks_predict(const float *x, const float (&MED)[NF], const float (&ESC)[NF],
                      const float (&W1)[NF][NH], const float (&B1)[NH],
                      const float (&W2)[NH][NC], const float (&B2)[NC], float *prob) {
  float xs[NF], h[NH], o[NC];
  for (int i = 0; i < NF; i++) xs[i] = (x[i] - MED[i]) / ESC[i];
  for (int j = 0; j < NH; j++) { float s = B1[j]; for (int i = 0; i < NF; i++) s += xs[i] * W1[i][j]; h[j] = s > 0 ? s : 0; }
  float mx = -1e9f;
  for (int c = 0; c < NC; c++) { float s = B2[c]; for (int j = 0; j < NH; j++) s += h[j] * W2[j][c]; o[c] = s; if (s > mx) mx = s; }
  float tot = 0; for (int c = 0; c < NC; c++) { o[c] = expf(o[c] - mx); tot += o[c]; }
  int best = 0; for (int c = 0; c < NC; c++) { prob[c] = o[c] / tot; if (prob[c] > prob[best]) best = c; }
  return best;
}
