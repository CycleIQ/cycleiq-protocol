/* Runs the conformance vectors, as a consumer's host tests do. */

#include <stdio.h>

#include "../vectors/cycleiq_vectors.h"

static void report(const char *name, const char *why) {
  fprintf(stderr, "vector %s: %s\n", name, why);
}

int main(void) {
  const int failures = cycleiq_vectors_run(report);
  if (failures != 0) {
    fprintf(stderr, "%d vectors failed\n", failures);
  }
  return failures == 0 ? 0 : 1;
}
