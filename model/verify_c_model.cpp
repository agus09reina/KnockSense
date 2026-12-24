// KnockSense - checks that the C feature extraction and model give the same
// result as Python. Build: g++ -O2 -I../firmware/03_door_node verify_c_model.cpp -o verify
// Input (stdin): one window per line -> label followed by 600 numbers (x,y,z x 200)
#include <cstdio>
#include "knock_features.h"
#include "knock_model.h"
int main() {
  static float v[KS_WINDOW][3]; char label;
  while (scanf(" %c", &label) == 1) {
    for (int i = 0; i < KS_WINDOW; i++) for (int a = 0; a < 3; a++) scanf("%f", &v[i][a]);
    float f[16], p[3];
    ks_features(v, f);
    int c = ks_predict(f, FEAT_MEAN, FEAT_SCALE, KS_W1, KS_B1, KS_W2, KS_B2, p);
    printf("%c", label); for (int i = 0; i < 16; i++) printf(" %.5f", f[i]);
    printf(" | %d %.4f %.4f %.4f\n", c, p[0], p[1], p[2]);
  }
}
