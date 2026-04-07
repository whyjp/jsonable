#!/bin/bash
# ============================================================
# run_benchmark.sh - Build & run dual-backend benchmark suite
#
# Usage:
#   bash benchmark/run_benchmark.sh
#
# Output:
#   - benchmark/results_rapidjson.csv
#   - benchmark/results_yyjson.csv
#   - docs/BENCHMARK.md  (auto-generated comparison report)
# ============================================================

set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"
BUILD_DIR="$SCRIPT_DIR/build"
RESULTS_DIR="$SCRIPT_DIR"
DOCS_DIR="$PROJECT_DIR/docs"

echo "============================================"
echo "  Jsonable Benchmark Suite"
echo "============================================"
echo "Project: $PROJECT_DIR"
echo ""

# ── Build ──
echo "[1/4] Building benchmark executables..."
mkdir -p "$BUILD_DIR"
cd "$BUILD_DIR"

cmake "$SCRIPT_DIR" -DCMAKE_BUILD_TYPE=Release 2>&1 | tail -5
cmake --build . --config Release --parallel 2>&1 | tail -10

# Locate executables (handle MSVC multi-config)
RAPID_EXE="$BUILD_DIR/bench_rapidjson"
YYJSON_EXE="$BUILD_DIR/bench_yyjson"
if [ -f "$BUILD_DIR/Release/bench_rapidjson.exe" ]; then
    RAPID_EXE="$BUILD_DIR/Release/bench_rapidjson.exe"
    YYJSON_EXE="$BUILD_DIR/Release/bench_yyjson.exe"
elif [ -f "$BUILD_DIR/bench_rapidjson.exe" ]; then
    RAPID_EXE="$BUILD_DIR/bench_rapidjson.exe"
    YYJSON_EXE="$BUILD_DIR/bench_yyjson.exe"
fi

if [ ! -f "$RAPID_EXE" ] || [ ! -f "$YYJSON_EXE" ]; then
    echo "ERROR: Could not find benchmark executables!"
    echo "Looked for: $RAPID_EXE, $YYJSON_EXE"
    ls -la "$BUILD_DIR/" "$BUILD_DIR/Release/" 2>/dev/null || true
    exit 1
fi

echo ""

# ── Run benchmarks ──
echo "[2/4] Running RapidJSON benchmark..."
"$RAPID_EXE" > "$RESULTS_DIR/results_rapidjson.csv" 2>"$RESULTS_DIR/summary_rapidjson.txt"
echo "  Done. See summary_rapidjson.txt"

echo "[3/4] Running yyjson benchmark..."
"$YYJSON_EXE" > "$RESULTS_DIR/results_yyjson.csv" 2>"$RESULTS_DIR/summary_yyjson.txt"
echo "  Done. See summary_yyjson.txt"

# Show summaries
cat "$RESULTS_DIR/summary_rapidjson.txt"
cat "$RESULTS_DIR/summary_yyjson.txt"

# ── Generate comparison report ──
echo "[4/4] Generating comparison report..."
mkdir -p "$DOCS_DIR"

# Parse CSV files and generate markdown
python3 - "$RESULTS_DIR/results_rapidjson.csv" "$RESULTS_DIR/results_yyjson.csv" "$DOCS_DIR/BENCHMARK.md" << 'PYEOF'
import sys, csv
from collections import defaultdict
from datetime import datetime
import platform

rapid_file, yyjson_file, out_file = sys.argv[1], sys.argv[2], sys.argv[3]

def read_csv(path):
    results = {}
    with open(path, 'r') as f:
        reader = csv.DictReader(f)
        for row in reader:
            key = (row['Category'], row['Test'], row['DataSize'])
            results[key] = row
    return results

rapid = read_csv(rapid_file)
yyjson = read_csv(yyjson_file)

# Collect all keys preserving order
all_keys = list(dict.fromkeys(list(rapid.keys()) + list(yyjson.keys())))

# Group by category
categories = defaultdict(list)
for k in all_keys:
    categories[k[0]].append(k)

with open(out_file, 'w', encoding='utf-8') as f:
    f.write(f"""# Jsonable Benchmark Results

> **RapidJSON vs yyjson** backend performance comparison
>
> Generated: {datetime.now().strftime('%Y-%m-%d %H:%M')}
> Platform: {platform.system()} {platform.machine()}
> Build: Release (O2 optimization)

## Overview

This benchmark suite compares the two JSON backends supported by Jsonable:

| Backend | Description |
|---------|-------------|
| **RapidJSON** | Header-only C++ JSON library, contiguous memory layout |
| **yyjson** | High-performance C JSON library, linked-list based mutable API |

### Benchmark Categories

| Category | Description |
|----------|-------------|
| **Parse** | JSON string → C++ object deserialization |
| **Serialize** | C++ object → JSON string serialization |
| **Roundtrip** | Parse + Serialize cycle |
| **DOM** | Object construction, deep copy, set/get cycles |
| **RandomAccess** | Key lookup patterns (positional, scatter, worst-case) |

### Data Sizes

| Size | Approximate Bytes | Description |
|------|------------------|-------------|
| Tiny | ~50 B | Minimal flat object |
| Small | ~200-500 B | Typical API response |
| Medium | ~2-5 KB | Nested objects with arrays |
| Large | ~20-50 KB | Large arrays, many fields |
| Huge | ~200-500 KB | Stress test payload |

---

""")

    cat_order = ['Parse', 'Serialize', 'Roundtrip', 'DOM', 'RandomAccess']
    cat_titles = {
        'Parse': 'Parse (Read)',
        'Serialize': 'Serialize (Write)',
        'Roundtrip': 'Roundtrip (Parse + Serialize)',
        'DOM': 'DOM Manipulation',
        'RandomAccess': 'Random Access'
    }
    cat_descriptions = {
        'Parse': 'Measures JSON string parsing and deserialization into C++ objects. Higher ops/s and MB/s = better.',
        'Serialize': 'Measures C++ object serialization to JSON strings. Higher ops/s and MB/s = better.',
        'Roundtrip': 'Measures complete parse → serialize cycle. Represents real-world usage pattern.',
        'DOM': 'Measures object construction, field setting, and deep copy operations.',
        'RandomAccess': 'Measures key lookup performance. yyjson uses linked-list (O(n) lookup) vs RapidJSON contiguous array (better cache locality).'
    }

    for cat in cat_order:
        if cat not in categories:
            continue
        keys = categories[cat]
        title = cat_titles.get(cat, cat)
        desc = cat_descriptions.get(cat, '')

        f.write(f"## {title}\n\n")
        f.write(f"{desc}\n\n")

        # Determine columns based on category
        if cat == 'RandomAccess':
            f.write("| Test | Size | RapidJSON (ms) | yyjson (ms) | Ratio | Winner |\n")
            f.write("|------|------|---------------:|------------:|------:|--------|\n")
        elif cat == 'DOM':
            f.write("| Test | Size | RapidJSON ops/s | yyjson ops/s | Ratio | Winner |\n")
            f.write("|------|------|----------------:|-------------:|------:|--------|\n")
        else:
            f.write("| Test | Size | RapidJSON MB/s | yyjson MB/s | RapidJSON ops/s | yyjson ops/s | Ratio | Winner |\n")
            f.write("|------|------|---------------:|------------:|----------------:|-------------:|------:|--------|\n")

        for k in keys:
            r = rapid.get(k, {})
            y = yyjson.get(k, {})
            test_name = k[1]
            data_size = k[2]

            if cat == 'RandomAccess':
                r_ms = float(r.get('TotalMs', 0))
                y_ms = float(y.get('TotalMs', 0))
                if r_ms > 0 and y_ms > 0:
                    ratio = r_ms / y_ms
                    winner = '**yyjson**' if ratio > 1.05 else ('**RapidJSON**' if ratio < 0.95 else 'Tie')
                    f.write(f"| {test_name} | {data_size} | {r_ms:.2f} | {y_ms:.2f} | {ratio:.2f}x | {winner} |\n")
                else:
                    f.write(f"| {test_name} | {data_size} | N/A | N/A | - | - |\n")
            elif cat == 'DOM':
                r_ops = float(r.get('OpsPerSec', 0))
                y_ops = float(y.get('OpsPerSec', 0))
                if r_ops > 0 and y_ops > 0:
                    ratio = y_ops / r_ops
                    winner = '**yyjson**' if ratio > 1.05 else ('**RapidJSON**' if ratio < 0.95 else 'Tie')
                    f.write(f"| {test_name} | {data_size} | {r_ops:,.0f} | {y_ops:,.0f} | {ratio:.2f}x | {winner} |\n")
                else:
                    f.write(f"| {test_name} | {data_size} | N/A | N/A | - | - |\n")
            else:
                r_mbps = float(r.get('MBperSec', 0))
                y_mbps = float(y.get('MBperSec', 0))
                r_ops = float(r.get('OpsPerSec', 0))
                y_ops = float(y.get('OpsPerSec', 0))
                if r_mbps > 0 and y_mbps > 0:
                    ratio = y_mbps / r_mbps
                    winner = '**yyjson**' if ratio > 1.05 else ('**RapidJSON**' if ratio < 0.95 else 'Tie')
                    f.write(f"| {test_name} | {data_size} | {r_mbps:.1f} | {y_mbps:.1f} | {r_ops:,.0f} | {y_ops:,.0f} | {ratio:.2f}x | {winner} |\n")
                else:
                    f.write(f"| {test_name} | {data_size} | N/A | N/A | N/A | N/A | - | - |\n")

        f.write("\n")

    # Summary section
    f.write("""---

## Summary & Analysis

### Key Observations

1. **Parse Performance**: yyjson's C-based parser typically shows higher throughput for raw parsing, especially on larger payloads where SIMD optimizations matter.

2. **Serialize Performance**: Both backends show comparable serialization speed through the Jsonable abstraction layer.

3. **Random Access**: RapidJSON's contiguous memory layout provides better cache locality for key lookups. yyjson's mutable API uses a linked-list structure, making key access O(n) — this becomes visible on objects with many keys.

4. **DOM Construction**: Object building performance depends on memory allocation patterns. yyjson's pool allocator can be efficient for bulk operations.

### Methodology

- **Warmup**: 3 iterations before timing
- **Sampling**: 3 outer samples, median selected (reduces variance)
- **Optimization**: Release build with O2
- **Measurement**: `std::chrono::high_resolution_clock`
- **Anti-optimization**: `volatile` sinks prevent dead-code elimination

### Reproducing Results

```bash
# From project root
bash benchmark/run_benchmark.sh
```

Or manually:
```bash
cd benchmark
mkdir -p build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . --config Release
./bench_rapidjson > results_rapidjson.csv
./bench_yyjson > results_yyjson.csv
```

---

*Generated by Jsonable Benchmark Suite*
""")

print(f"Report written to {out_file}")
print(f"Total tests: {len(all_keys)}")

# Print quick winner summary
rapid_wins = 0
yyjson_wins = 0
ties = 0
for k in all_keys:
    r = rapid.get(k, {})
    y = yyjson.get(k, {})
    r_ops = float(r.get('OpsPerSec', 0))
    y_ops = float(y.get('OpsPerSec', 0))
    if r_ops > 0 and y_ops > 0:
        ratio = y_ops / r_ops
        if ratio > 1.05: yyjson_wins += 1
        elif ratio < 0.95: rapid_wins += 1
        else: ties += 1

print(f"\nQuick tally: RapidJSON wins={rapid_wins}, yyjson wins={yyjson_wins}, ties={ties}")
PYEOF

echo ""
echo "============================================"
echo "  Benchmark complete!"
echo "  Results: $DOCS_DIR/BENCHMARK.md"
echo "============================================"
