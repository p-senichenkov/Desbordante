#include "tests/common/all_csv_configs.h"
#include "tests/memory/algorithms.h"

int main() {
    memory::UCCPACVerifierMemory(tests::kIowa5k, {2, 8, 12, 14});
}
