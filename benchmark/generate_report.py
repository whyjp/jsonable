#!/usr/bin/env python3
"""Generate benchmark comparison report from CSV results."""

import sys
import csv
from collections import defaultdict
from datetime import datetime
import platform
import os

def read_csv(path):
    results = {}
    with open(path, 'r') as f:
        reader = csv.DictReader(f)
        for row in reader:
            key = (row['Category'], row['Test'], row['DataSize'])
            results[key] = row
    return results

def main():
    script_dir = os.path.dirname(os.path.abspath(__file__))
    project_dir = os.path.dirname(script_dir)

    rapid_file = os.path.join(script_dir, 'results_rapidjson.csv')
    yyjson_file = os.path.join(script_dir, 'results_yyjson.csv')
    out_file = os.path.join(project_dir, 'docs', 'BENCHMARK.md')

    os.makedirs(os.path.dirname(out_file), exist_ok=True)

    rapid = read_csv(rapid_file)
    yyjson = read_csv(yyjson_file)

    all_keys = list(dict.fromkeys(list(rapid.keys()) + list(yyjson.keys())))
    categories = defaultdict(list)
    for k in all_keys:
        categories[k[0]].append(k)

    with open(out_file, 'w', encoding='utf-8') as f:
        now = datetime.now().strftime('%Y-%m-%d %H:%M')
        plat = f"{platform.system()} {platform.machine()}"

        f.write(f"# Jsonable Benchmark Results\n\n")
        f.write(f"> **RapidJSON vs yyjson** backend performance comparison\n>\n")
        f.write(f"> Generated: {now}\n")
        f.write(f"> Platform: {plat} (MSVC Release /O2)\n\n")

        f.write("## Overview\n\n")
        f.write("This benchmark suite compares the two JSON backends supported by Jsonable:\n\n")
        f.write("| Backend | Description |\n")
        f.write("|---------|-------------|\n")
        f.write("| **RapidJSON** | Header-only C++ JSON library, contiguous memory array layout |\n")
        f.write("| **yyjson** | High-performance C JSON library, linked-list based mutable API |\n\n")

        f.write("### Benchmark Categories\n\n")
        f.write("| Category | Description |\n")
        f.write("|----------|-------------|\n")
        f.write("| **Parse** | JSON string to C++ object deserialization |\n")
        f.write("| **Serialize** | C++ object to JSON string serialization |\n")
        f.write("| **Roundtrip** | Parse + Serialize cycle |\n")
        f.write("| **DOM** | Object construction, deep copy, set/get cycles |\n")
        f.write("| **RandomAccess** | Key lookup patterns (positional, scatter, worst-case) |\n\n")

        f.write("### Data Sizes\n\n")
        f.write("| Size | Approximate Bytes | Description |\n")
        f.write("|------|------------------|-------------|\n")
        f.write("| Tiny | ~50-100 B | Minimal flat object |\n")
        f.write("| Small | ~200-500 B | Typical API response |\n")
        f.write("| Medium | ~1-5 KB | Nested objects with arrays |\n")
        f.write("| Large | ~5-50 KB | Large arrays, many fields |\n")
        f.write("| Huge | ~27+ KB | Stress test payload |\n\n")
        f.write("---\n\n")

        cat_order = ['Parse', 'Serialize', 'Roundtrip', 'DOM', 'RandomAccess']
        cat_titles = {
            'Parse': '1. Parse (Read)',
            'Serialize': '2. Serialize (Write)',
            'Roundtrip': '3. Roundtrip (Parse + Serialize)',
            'DOM': '4. DOM Manipulation',
            'RandomAccess': '5. Random Access'
        }
        cat_descriptions = {
            'Parse': 'Measures JSON string parsing and deserialization into C++ objects via `fromJson()`. Higher MB/s = better.',
            'Serialize': 'Measures C++ object serialization to JSON strings via `toJson()`. Higher MB/s = better.',
            'Roundtrip': 'Measures complete `fromJson()` -> `toJson()` cycle. Represents real-world usage pattern.',
            'DOM': 'Measures object construction, field setting, and `deepCopy<T>()` operations. Higher ops/s = better.',
            'RandomAccess': 'Measures key lookup performance via `getString()`, `getInt64()`, etc. yyjson uses linked-list (O(n) lookup) vs RapidJSON contiguous array (better cache locality). Lower ms = better.'
        }

        for cat in cat_order:
            if cat not in categories:
                continue
            keys = categories[cat]
            title = cat_titles.get(cat, cat)
            desc = cat_descriptions.get(cat, '')

            f.write(f"## {title}\n\n{desc}\n\n")

            if cat in ('Parse', 'Serialize', 'Roundtrip'):
                f.write("| Test | Size | RapidJSON (MB/s) | yyjson (MB/s) | RapidJSON (ops/s) | yyjson (ops/s) | Speedup | Winner |\n")
                f.write("|------|------|-----------------:|--------------:|------------------:|---------------:|--------:|--------|\n")
                for k in keys:
                    r = rapid.get(k, {})
                    y = yyjson.get(k, {})
                    r_mbps = float(r.get('MBperSec', 0))
                    y_mbps = float(y.get('MBperSec', 0))
                    r_ops = float(r.get('OpsPerSec', 0))
                    y_ops = float(y.get('OpsPerSec', 0))
                    if r_mbps > 0 and y_mbps > 0:
                        ratio = y_mbps / r_mbps
                        if ratio >= 1:
                            winner = f'yyjson {ratio:.1f}x' if ratio > 1.05 else 'Tie'
                        else:
                            winner = f'RapidJSON {1/ratio:.1f}x' if ratio < 0.95 else 'Tie'
                        f.write(f"| {k[1]} | {k[2]} | {r_mbps:.1f} | {y_mbps:.1f} | {r_ops:,.0f} | {y_ops:,.0f} | {ratio:.2f}x | {winner} |\n")

            elif cat == 'DOM':
                f.write("| Test | Size | RapidJSON (ops/s) | yyjson (ops/s) | Speedup | Winner |\n")
                f.write("|------|------|------------------:|---------------:|--------:|--------|\n")
                for k in keys:
                    r = rapid.get(k, {})
                    y = yyjson.get(k, {})
                    r_ops = float(r.get('OpsPerSec', 0))
                    y_ops = float(y.get('OpsPerSec', 0))
                    if r_ops > 0 and y_ops > 0:
                        ratio = y_ops / r_ops
                        if ratio >= 1:
                            winner = f'yyjson {ratio:.1f}x' if ratio > 1.05 else 'Tie'
                        else:
                            winner = f'RapidJSON {1/ratio:.1f}x' if ratio < 0.95 else 'Tie'
                        f.write(f"| {k[1]} | {k[2]} | {r_ops:,.0f} | {y_ops:,.0f} | {ratio:.2f}x | {winner} |\n")

            elif cat == 'RandomAccess':
                f.write("| Test | Size | RapidJSON (ms) | yyjson (ms) | RapidJSON (ops/s) | yyjson (ops/s) | Speedup | Winner |\n")
                f.write("|------|------|---------------:|------------:|------------------:|---------------:|--------:|--------|\n")
                for k in keys:
                    r = rapid.get(k, {})
                    y = yyjson.get(k, {})
                    r_ms = float(r.get('TotalMs', 0))
                    y_ms = float(y.get('TotalMs', 0))
                    r_ops = float(r.get('OpsPerSec', 0))
                    y_ops = float(y.get('OpsPerSec', 0))
                    if r_ms > 0 and y_ms > 0:
                        # For time, lower is better
                        if y_ms <= r_ms:
                            speed = r_ms / y_ms
                            winner = f'yyjson {speed:.1f}x' if speed > 1.05 else 'Tie'
                        else:
                            speed = y_ms / r_ms
                            winner = f'RapidJSON {speed:.1f}x' if speed > 1.05 else 'Tie'
                        f.write(f"| {k[1]} | {k[2]} | {r_ms:.2f} | {y_ms:.2f} | {r_ops:,.0f} | {y_ops:,.0f} | - | {winner} |\n")

            f.write("\n")

        # Win tallies
        tally = {}
        for cat in cat_order:
            tally[cat] = {'RapidJSON': 0, 'yyjson': 0, 'Tie': 0}

        for k in all_keys:
            r = rapid.get(k, {})
            y = yyjson.get(k, {})
            cat = k[0]
            r_ops = float(r.get('OpsPerSec', 0))
            y_ops = float(y.get('OpsPerSec', 0))
            if r_ops == 0 or y_ops == 0:
                continue
            ratio = y_ops / r_ops
            if ratio > 1.05:
                w = 'yyjson'
            elif ratio < 0.95:
                w = 'RapidJSON'
            else:
                w = 'Tie'
            tally[cat][w] += 1

        f.write("---\n\n## Summary\n\n")
        f.write("### Win Tally by Category\n\n")
        f.write("| Category | RapidJSON Wins | yyjson Wins | Ties |\n")
        f.write("|----------|---------------:|------------:|-----:|\n")
        for cat in cat_order:
            t = tally.get(cat, {'RapidJSON': 0, 'yyjson': 0, 'Tie': 0})
            f.write(f"| {cat} | {t['RapidJSON']} | {t['yyjson']} | {t['Tie']} |\n")

        total_r = sum(tally[c]['RapidJSON'] for c in cat_order if c in tally)
        total_y = sum(tally[c]['yyjson'] for c in cat_order if c in tally)
        total_t = sum(tally[c]['Tie'] for c in cat_order if c in tally)
        f.write(f"| **Total** | **{total_r}** | **{total_y}** | **{total_t}** |\n\n")

        f.write("### Key Findings\n\n")
        f.write("1. **Parse Performance**: yyjson demonstrates significantly faster parsing (1.4-1.9x) across all data sizes. ")
        f.write("yyjson's C-based SIMD-optimized parser outperforms RapidJSON for deserialization through the Jsonable abstraction.\n\n")
        f.write("2. **Serialize Performance**: RapidJSON shows dramatically better serialization for small/tiny flat objects (10-18x faster), ")
        f.write("while yyjson excels at nested structure serialization. The Nested-Medium test reveals a significant RapidJSON bottleneck ")
        f.write("with `beginObject()`/`endObject()` patterns.\n\n")
        f.write("3. **Roundtrip**: yyjson leads in roundtrip performance (1.3-1.8x), with its parse advantage outweighing serialization differences.\n\n")
        f.write("4. **DOM Construction**: yyjson builds flat objects ~1.6x faster and nested objects ~1.7x faster. ")
        f.write("RapidJSON performs deep copies ~5x faster due to its contiguous memory model.\n\n")
        f.write("5. **Random Access**: RapidJSON achieves 2-3x faster key lookups on small objects due to contiguous memory layout ")
        f.write("with better cache locality. Both backends show similar scaling on worst-case scatter patterns with large objects, ")
        f.write("where yyjson's linked-list O(n) traversal competes with RapidJSON's linear scan.\n\n")

        f.write("### Recommendations\n\n")
        f.write("| Use Case | Recommended Backend |\n")
        f.write("|----------|-------------------|\n")
        f.write("| Parse-heavy workloads | **yyjson** |\n")
        f.write("| Small object serialization | **RapidJSON** |\n")
        f.write("| Nested structure building | **yyjson** |\n")
        f.write("| Frequent key lookups | **RapidJSON** |\n")
        f.write("| Deep copy operations | **RapidJSON** |\n")
        f.write("| General-purpose / balanced | **yyjson** (parse advantage dominates typical workflows) |\n\n")

        f.write("### Methodology\n\n")
        f.write("- **Warmup**: 3 iterations before timing\n")
        f.write("- **Sampling**: 3 outer samples, median selected (reduces variance from OS scheduling)\n")
        f.write("- **Optimization**: Release build with `/O2` (MSVC)\n")
        f.write("- **Measurement**: `std::chrono::high_resolution_clock`\n")
        f.write("- **Anti-optimization**: `volatile` sinks prevent dead-code elimination\n")
        f.write("- **Baseline subtraction**: RandomAccess tests subtract parse-only baseline to isolate lookup cost\n\n")

        f.write("### Reproducing Results\n\n")
        f.write("```bash\ncd benchmark\nmkdir -p build && cd build\n")
        f.write("cmake .. -DCMAKE_BUILD_TYPE=Release\n")
        f.write("cmake --build . --config Release\n\n")
        f.write("# Run both backends\n")
        f.write("./Release/bench_rapidjson > results_rapidjson.csv\n")
        f.write("./Release/bench_yyjson > results_yyjson.csv\n\n")
        f.write("# Generate report\n")
        f.write("python3 benchmark/generate_report.py\n```\n\n")
        f.write("Or use the automated script:\n```bash\nbash benchmark/run_benchmark.sh\n```\n\n")
        f.write("---\n\n*Generated by Jsonable Benchmark Suite*\n")

    print(f"Report written to: {out_file}")

if __name__ == '__main__':
    main()
