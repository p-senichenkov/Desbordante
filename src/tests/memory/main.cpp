#include "tests/common/all_csv_configs.h"
#include "tests/memory/algorithms.h"

int main() {
    memory::HistogramUCCPACVerifierMemory(tests::kIowa5k, 1000, {2, 3, 8, 9});
}
