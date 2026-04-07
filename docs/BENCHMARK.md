# Jsonable Benchmark Results

> **RapidJSON vs yyjson** backend performance comparison
>
> Generated: 2026-04-08 03:03
> Platform: Windows AMD64 (MSVC Release /O2)

## Overview

This benchmark suite compares the two JSON backends supported by Jsonable:

| Backend | Description |
|---------|-------------|
| **RapidJSON** | Header-only C++ JSON library, contiguous memory array layout |
| **yyjson** | High-performance C JSON library, linked-list based mutable API |

### Benchmark Categories

| Category | Description |
|----------|-------------|
| **Parse** | JSON string to C++ object deserialization |
| **Serialize** | C++ object to JSON string serialization |
| **Roundtrip** | Parse + Serialize cycle |
| **DOM** | Object construction, deep copy, set/get cycles |
| **RandomAccess** | Key lookup patterns (positional, scatter, worst-case) |

### Data Sizes

| Size | Approximate Bytes | Description |
|------|------------------|-------------|
| Tiny | ~50-100 B | Minimal flat object |
| Small | ~200-500 B | Typical API response |
| Medium | ~1-5 KB | Nested objects with arrays |
| Large | ~5-50 KB | Large arrays, many fields |
| Huge | ~27+ KB | Stress test payload |

---

## 1. Parse (Read)

Measures JSON string parsing and deserialization into C++ objects via `fromJson()`. Higher MB/s = better.

| Test | Size | RapidJSON (MB/s) | yyjson (MB/s) | RapidJSON (ops/s) | yyjson (ops/s) | Speedup | Winner |
|------|------|-----------------:|--------------:|------------------:|---------------:|--------:|--------|
| Flat-Tiny | Tiny | 88.8 | 147.1 | 941,013 | 1,558,264 | 1.66x | yyjson 1.7x |
| Flat-Small | Small | 102.9 | 148.3 | 606,119 | 873,851 | 1.44x | yyjson 1.4x |
| Nested-Med | Medium | 315.5 | 603.8 | 231,163 | 442,427 | 1.91x | yyjson 1.9x |
| Flat-Large | Large | 200.8 | 313.2 | 45,649 | 71,184 | 1.56x | yyjson 1.6x |
| Flat-Huge | Huge | 120.3 | 121.4 | 4,631 | 4,673 | 1.01x | Tie |

## 2. Serialize (Write)

Measures C++ object serialization to JSON strings via `toJson()`. Higher MB/s = better.

| Test | Size | RapidJSON (MB/s) | yyjson (MB/s) | RapidJSON (ops/s) | yyjson (ops/s) | Speedup | Winner |
|------|------|-----------------:|--------------:|------------------:|---------------:|--------:|--------|
| Flat-Tiny | Tiny | 108.9 | 5.9 | 1,153,516 | 62,320 | 0.05x | RapidJSON 18.5x |
| Flat-Small | Small | 161.7 | 10.3 | 952,408 | 60,992 | 0.06x | RapidJSON 15.6x |
| Nested-Med | Medium | 0.1 | 75.1 | 92 | 55,057 | 626.17x | yyjson 626.2x |
| Flat-Large | Large | 239.4 | 166.3 | 54,427 | 37,806 | 0.69x | RapidJSON 1.4x |
| Flat-Huge | Huge | 150.6 | 295.8 | 5,798 | 11,389 | 1.96x | yyjson 2.0x |

## 3. Roundtrip (Parse + Serialize)

Measures complete `fromJson()` -> `toJson()` cycle. Represents real-world usage pattern.

| Test | Size | RapidJSON (MB/s) | yyjson (MB/s) | RapidJSON (ops/s) | yyjson (ops/s) | Speedup | Winner |
|------|------|-----------------:|--------------:|------------------:|---------------:|--------:|--------|
| Flat-Tiny | Tiny | 48.2 | 85.7 | 510,953 | 907,617 | 1.78x | yyjson 1.8x |
| Flat-Small | Small | 61.1 | 99.9 | 360,185 | 588,400 | 1.63x | yyjson 1.6x |
| Nested-Med | Medium | 132.9 | 300.2 | 97,370 | 219,986 | 2.26x | yyjson 2.3x |
| Flat-Large | Large | 143.1 | 217.2 | 32,519 | 49,364 | 1.52x | yyjson 1.5x |
| Flat-Huge | Huge | 111.4 | 116.8 | 4,288 | 4,496 | 1.05x | Tie |

## 4. DOM Manipulation

Measures object construction, field setting, and `deepCopy<T>()` operations. Higher ops/s = better.

| Test | Size | RapidJSON (ops/s) | yyjson (ops/s) | Speedup | Winner |
|------|------|------------------:|---------------:|--------:|--------|
| Build-Flat | Small | 984,688 | 1,538,580 | 1.56x | yyjson 1.6x |
| Build-Nested | Medium | 192,621 | 332,343 | 1.73x | yyjson 1.7x |
| DeepCopy-Small | Small | 274,961 | 54,021 | 0.20x | RapidJSON 5.1x |
| DeepCopy-Large | Large | 20,240 | 20,451 | 1.01x | Tie |
| SetGet-Cycle | Small | 327,353 | 455,776 | 1.39x | yyjson 1.4x |

## 5. Random Access

Measures key lookup performance via `getString()`, `getInt64()`, etc. yyjson uses linked-list (O(n) lookup) vs RapidJSON contiguous array (better cache locality). Lower ms = better.

| Test | Size | RapidJSON (ms) | yyjson (ms) | RapidJSON (ops/s) | yyjson (ops/s) | Speedup | Winner |
|------|------|---------------:|------------:|------------------:|---------------:|--------:|--------|
| 5keys-First | Tiny | 0.74 | 1.51 | 27,008,778 | 13,257,325 | - | RapidJSON 2.0x |
| 5keys-Last | Tiny | 1.17 | 1.40 | 17,047,392 | 14,333,835 | - | RapidJSON 1.2x |
| 5keys-AllSeq | Tiny | 4.75 | 6.59 | 4,215,318 | 3,034,855 | - | RapidJSON 1.4x |
| 20keys-First | Small | 1.18 | 2.33 | 8,461,669 | 4,297,379 | - | RapidJSON 2.0x |
| 20keys-Mid | Small | 1.41 | 2.36 | 7,116,425 | 4,231,013 | - | RapidJSON 1.7x |
| 20keys-Last | Small | 1.08 | 2.37 | 9,225,092 | 4,216,918 | - | RapidJSON 2.2x |
| 20keys-Scatter | Small | 10.96 | 23.52 | 912,434 | 425,159 | - | RapidJSON 2.1x |
| 100keys-First | Medium | 0.40 | 0.13 | 12,632,643 | 37,907,506 | - | yyjson 3.0x |
| 100keys-Mid | Medium | 12.93 | 5.48 | 386,692 | 911,976 | - | yyjson 2.4x |
| 100keys-Last | Medium | 17.39 | 10.51 | 287,599 | 475,864 | - | yyjson 1.7x |
| 100keys-Worst | Medium | 433.00 | 215.70 | 11,547 | 23,180 | - | yyjson 2.0x |

---

## Summary

### Win Tally by Category

| Category | RapidJSON Wins | yyjson Wins | Ties |
|----------|---------------:|------------:|-----:|
| Parse | 0 | 4 | 1 |
| Serialize | 3 | 2 | 0 |
| Roundtrip | 0 | 4 | 1 |
| DOM | 1 | 3 | 1 |
| RandomAccess | 7 | 4 | 0 |
| **Total** | **11** | **17** | **3** |

### Key Findings

1. **Parse Performance**: yyjson demonstrates significantly faster parsing (1.4-1.9x) across all data sizes. yyjson's C-based SIMD-optimized parser outperforms RapidJSON for deserialization through the Jsonable abstraction.

2. **Serialize Performance**: RapidJSON shows dramatically better serialization for small/tiny flat objects (10-18x faster), while yyjson excels at nested structure serialization. The Nested-Medium test reveals a significant RapidJSON bottleneck with `beginObject()`/`endObject()` patterns.

3. **Roundtrip**: yyjson leads in roundtrip performance (1.3-1.8x), with its parse advantage outweighing serialization differences.

4. **DOM Construction**: yyjson builds flat objects ~1.6x faster and nested objects ~1.7x faster. RapidJSON performs deep copies ~5x faster due to its contiguous memory model.

5. **Random Access**: RapidJSON achieves 2-3x faster key lookups on small objects due to contiguous memory layout with better cache locality. Both backends show similar scaling on worst-case scatter patterns with large objects, where yyjson's linked-list O(n) traversal competes with RapidJSON's linear scan.

### Recommendations

| Use Case | Recommended Backend |
|----------|-------------------|
| Parse-heavy workloads | **yyjson** |
| Small object serialization | **RapidJSON** |
| Nested structure building | **yyjson** |
| Frequent key lookups | **RapidJSON** |
| Deep copy operations | **RapidJSON** |
| General-purpose / balanced | **yyjson** (parse advantage dominates typical workflows) |

### Methodology

- **Warmup**: 3 iterations before timing
- **Sampling**: 3 outer samples, median selected (reduces variance from OS scheduling)
- **Optimization**: Release build with `/O2` (MSVC)
- **Measurement**: `std::chrono::high_resolution_clock`
- **Anti-optimization**: `volatile` sinks prevent dead-code elimination
- **Baseline subtraction**: RandomAccess tests subtract parse-only baseline to isolate lookup cost

### Reproducing Results

```bash
cd benchmark
mkdir -p build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . --config Release

# Run both backends
./Release/bench_rapidjson > results_rapidjson.csv
./Release/bench_yyjson > results_yyjson.csv

# Generate report
python3 benchmark/generate_report.py
```

Or use the automated script:
```bash
bash benchmark/run_benchmark.sh
```

---

*Generated by Jsonable Benchmark Suite*
