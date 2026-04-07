/**
 * BenchmarkMain.cpp - Comprehensive RapidJSON vs yyjson Benchmark Suite
 *
 * Benchmark categories (following nativejson-benchmark / simdjson methodology):
 *   1. Parse    - JSON string -> object deserialization
 *   2. Serialize - object -> JSON string serialization
 *   3. Roundtrip - parse + serialize cycle
 *   4. DOM      - object construction, nested building, deep copy
 *   5. Random Access - key lookup patterns (sequential, scatter, positional)
 *
 * Data sizes:
 *   Tiny   ~50 B   |  Small  ~500 B  |  Medium  ~5 KB
 *   Large  ~50 KB   |  Huge   ~500 KB
 *
 * Output: CSV to stdout for automated comparison.
 * Build: Two executables from same source (bench_rapidjson / bench_yyjson).
 */

#include "../Jsonable.hpp"
#include <chrono>
#include <iostream>
#include <sstream>
#include <iomanip>
#include <vector>
#include <string>
#include <numeric>
#include <algorithm>
#include <cmath>
#include <functional>

using namespace json;
using Clock = std::chrono::high_resolution_clock;

// ============================================================
// Backend tag
// ============================================================
#ifdef JSONABLE_BACKEND_YYJSON
static const char* BACKEND = "yyjson";
#else
static const char* BACKEND = "RapidJSON";
#endif

// ============================================================
// Benchmark model classes
// ============================================================

// Flat object with mixed primitive types + arrays
class BenchFlat : public Jsonable {
public:
    std::string name;
    int64_t age = 0;
    double height = 0.0;
    float weight = 0.0f;
    bool active = false;
    uint32_t id = 0;
    std::vector<std::string> tags;
    std::vector<int64_t> scores;

    void loadFromJson() override {
        name   = getString("name");
        age    = getInt64("age");
        height = getDouble("height");
        weight = getFloat("weight");
        active = getBool("active");
        id     = getUInt32("id");
        tags   = getArray<std::string>("tags");
        scores = getArray<int64_t>("scores");
    }

    void saveToJson() override {
        setString("name", name);
        setInt64("age", age);
        setDouble("height", height);
        setFloat("weight", weight);
        setBool("active", active);
        setUInt32("id", id);
        setArray("tags", tags);
        setArray("scores", scores);
    }
};

// Nested object with begin/end pattern
class BenchNested : public Jsonable {
public:
    std::string department;
    int64_t budget = 0;
    std::vector<std::string> members;
    // projects stored as nested objects in saveToJson
    int projectCount = 5;

    void loadFromJson() override {
        department = getString("department");
        budget     = getInt64("budget");
        members    = getArray<std::string>("members");
        // projects read via iteration would require more complex code;
        // for benchmark we focus on the parse overhead
    }

    void saveToJson() override {
        setString("department", department);
        setInt64("budget", budget);
        setArray("members", members);

        beginArray("projects");
        for (int i = 0; i < projectCount; ++i) {
            beginObject();
            setString("name", "Project_" + std::to_string(i));
            setInt64("priority", i + 1);
            setBool("active", i % 2 == 0);
            setDouble("cost", 1000.0 * (i + 1));
            beginArray("tags");
            pushString("alpha");
            pushString("beta");
            pushString("gamma");
            endArray();
            endObject();
        }
        endArray();
    }
};

// Deep-nesting stress test
class BenchDeep : public Jsonable {
public:
    std::string value;
    int depth = 0;

    void loadFromJson() override {
        value = getString("value", "");
        depth = static_cast<int>(getInt64("depth", 0));
    }

    void saveToJson() override {
        setString("value", value);
        setInt64("depth", depth);
    }
};

// Random access reader - reads specific keys from parsed JSON
class RandomAccessReader : public Jsonable {
public:
    std::vector<const char*> keysToRead;
    // sinks to prevent optimization
    std::string strSink;
    int64_t intSink = 0;
    double dblSink = 0.0;
    bool boolSink = false;

    void loadFromJson() override {
        for (const auto* key : keysToRead) {
            strSink  = getString(key, "");
            intSink += getInt64(key, 0);
            dblSink += getDouble(key, 0.0);
            boolSink = getBool(key, false);
        }
    }
    void saveToJson() override { setString("_", "x"); }
};

// ============================================================
// JSON data generators
// ============================================================

static std::string genTinyJson() {
    return R"({"name":"Jo","age":25,"height":170.5,"weight":65.0,"active":true,"id":1,"tags":["a"],"scores":[90]})";
}

static std::string genSmallJson(int seed = 0) {
    std::ostringstream o;
    o << R"({"name":"Person_)" << seed
      << R"(","age":)" << (20 + seed % 50)
      << R"(,"height":)" << std::fixed << std::setprecision(1) << (150.0 + seed % 50)
      << R"(,"weight":)" << std::setprecision(1) << (50.0f + seed % 40)
      << R"(,"active":)" << (seed % 2 == 0 ? "true" : "false")
      << R"(,"id":)" << (seed + 1000)
      << R"(,"tags":["reading","coding","gaming","hiking","cooking"])"
      << R"(,"scores":[85,92,78,96,88,73,91,84,77,95]})";
    return o.str();
}

static std::string genMediumJson(int seed = 0) {
    // ~5KB: nested object with arrays
    std::ostringstream o;
    o << R"({"department":"Dept_)" << seed
      << R"(","budget":)" << (100000 + seed * 1000)
      << R"(,"members":[)";
    for (int i = 0; i < 20; ++i) {
        if (i) o << ",";
        o << "\"Member_" << i << "\"";
    }
    o << R"(],"projects":[)";
    for (int p = 0; p < 10; ++p) {
        if (p) o << ",";
        o << R"({"name":"Project_)" << p
          << R"(","priority":)" << (p + 1)
          << R"(,"active":)" << (p % 2 == 0 ? "true" : "false")
          << R"(,"cost":)" << std::fixed << std::setprecision(2) << (1000.0 * (p + 1))
          << R"(,"tags":["alpha","beta","gamma","delta","epsilon"]})";
    }
    o << "]}";
    return o.str();
}

static std::string genLargeJson(int seed = 0) {
    // ~50KB: large arrays + many fields
    std::ostringstream o;
    o << R"({"name":"Large_)" << seed
      << R"(","age":30,"height":175.5,"weight":72.0,"active":true,"id":)" << seed;
    o << R"(,"tags":[)";
    for (int i = 0; i < 200; ++i) {
        if (i) o << ",";
        o << "\"tag_" << i << "\"";
    }
    o << R"(],"scores":[)";
    for (int i = 0; i < 500; ++i) {
        if (i) o << ",";
        o << (50 + i % 100);
    }
    o << R"(],"extra":{)";
    for (int i = 0; i < 50; ++i) {
        if (i) o << ",";
        o << "\"field_" << i << "\":";
        switch (i % 4) {
            case 0: o << "\"str_" << i << "\""; break;
            case 1: o << (i * 100); break;
            case 2: o << std::fixed << std::setprecision(3) << (i * 1.234); break;
            case 3: o << (i % 3 == 0 ? "true" : "false"); break;
        }
    }
    o << "}}";
    return o.str();
}

static std::string genHugeJson() {
    // ~500KB: array of 100 medium objects
    std::ostringstream o;
    o << R"({"name":"Huge","age":99,"height":180.0,"weight":80.0,"active":true,"id":0,"tags":[)";
    for (int i = 0; i < 1000; ++i) {
        if (i) o << ",";
        o << "\"tag_" << i << "\"";
    }
    o << R"(],"scores":[)";
    for (int i = 0; i < 5000; ++i) {
        if (i) o << ",";
        o << (i % 200);
    }
    o << "]}";
    return o.str();
}

// Random access JSON generators (flat objects with N keys)
static std::string genFlatObject(int numKeys) {
    std::ostringstream o;
    o << "{";
    for (int i = 0; i < numKeys; ++i) {
        if (i) o << ",";
        o << "\"key_" << std::setfill('0') << std::setw(3) << i << "\":";
        switch (i % 4) {
            case 0: o << "\"value_" << i << "\""; break;
            case 1: o << (i * 1000 + 7); break;
            case 2: o << std::fixed << std::setprecision(4) << (i * 0.1234); break;
            case 3: o << (i % 3 == 0 ? "true" : "false"); break;
        }
    }
    o << "}";
    return o.str();
}

// ============================================================
// Timing utilities
// ============================================================

struct BenchResult {
    std::string category;   // Parse, Serialize, Roundtrip, DOM, RandomAccess
    std::string testName;
    std::string dataSize;   // Tiny, Small, Medium, Large, Huge
    double totalMs;
    double opsPerSec;
    double mbPerSec;        // throughput where applicable
    size_t dataBytes;
    int iterations;
};

static std::vector<BenchResult> g_results;

static double medianOf(std::vector<double>& v) {
    std::sort(v.begin(), v.end());
    size_t n = v.size();
    if (n % 2 == 0) return (v[n/2 - 1] + v[n/2]) / 2.0;
    return v[n/2];
}

// Run a benchmark function `runs` times, take median of 3 outer samples
template<typename Fn>
static double benchMs(Fn fn, int runs) {
    // warmup
    for (int w = 0; w < std::min(3, runs); ++w) fn();

    std::vector<double> samples;
    for (int s = 0; s < 3; ++s) {
        auto t0 = Clock::now();
        for (int i = 0; i < runs; ++i) fn();
        auto t1 = Clock::now();
        samples.push_back(std::chrono::duration<double, std::milli>(t1 - t0).count());
    }
    return medianOf(samples);
}

static void record(const std::string& category, const std::string& test,
                   const std::string& size, double ms, int iters, size_t bytes) {
    double opsPerSec = (iters / (ms / 1000.0));
    double mbPerSec  = bytes > 0 ? ((double)bytes * iters / (1024.0 * 1024.0)) / (ms / 1000.0) : 0;
    g_results.push_back({category, test, size, ms, opsPerSec, mbPerSec, bytes, iters});
}

// ============================================================
// 1. PARSE benchmarks
// ============================================================

static void benchParse() {
    struct Case {
        std::string name; std::string size; std::string json; int iters;
    };
    std::vector<Case> cases = {
        {"Flat-Tiny",   "Tiny",   genTinyJson(),    20000},
        {"Flat-Small",  "Small",  genSmallJson(0),  10000},
        {"Nested-Med",  "Medium", genMediumJson(0),  5000},
        {"Flat-Large",  "Large",  genLargeJson(0),   1000},
        {"Flat-Huge",   "Huge",   genHugeJson(),      200},
    };

    for (auto& c : cases) {
        auto ms = benchMs([&]() {
            if (c.size == "Medium") {
                BenchNested obj; obj.fromJson(c.json);
            } else {
                BenchFlat obj; obj.fromJson(c.json);
            }
        }, c.iters);
        record("Parse", c.name, c.size, ms, c.iters, c.json.size());
    }
}

// ============================================================
// 2. SERIALIZE benchmarks
// ============================================================

static void benchSerialize() {
    // Prepare pre-parsed objects
    BenchFlat tiny;  tiny.fromJson(genTinyJson());
    BenchFlat small; small.fromJson(genSmallJson(0));
    BenchNested med; med.fromJson(genMediumJson(0));
    BenchFlat large; large.fromJson(genLargeJson(0));
    BenchFlat huge;  huge.fromJson(genHugeJson());

    struct Case {
        std::string name; std::string size; Jsonable* obj; int iters; size_t bytes;
    };
    std::vector<Case> cases = {
        {"Flat-Tiny",   "Tiny",   &tiny,  20000, genTinyJson().size()},
        {"Flat-Small",  "Small",  &small, 10000, genSmallJson(0).size()},
        {"Nested-Med",  "Medium", &med,    5000, genMediumJson(0).size()},
        {"Flat-Large",  "Large",  &large,  1000, genLargeJson(0).size()},
        {"Flat-Huge",   "Huge",   &huge,    200, genHugeJson().size()},
    };

    for (auto& c : cases) {
        auto ms = benchMs([&]() {
            volatile auto s = c.obj->toJson();
            (void)s;
        }, c.iters);
        record("Serialize", c.name, c.size, ms, c.iters, c.bytes);
    }
}

// ============================================================
// 3. ROUNDTRIP benchmarks
// ============================================================

static void benchRoundtrip() {
    struct Case {
        std::string name; std::string size; std::string json; int iters; bool nested;
    };
    std::vector<Case> cases = {
        {"Flat-Tiny",   "Tiny",   genTinyJson(),    15000, false},
        {"Flat-Small",  "Small",  genSmallJson(0),   8000, false},
        {"Nested-Med",  "Medium", genMediumJson(0),  3000, true},
        {"Flat-Large",  "Large",  genLargeJson(0),    800, false},
        {"Flat-Huge",   "Huge",   genHugeJson(),      150, false},
    };

    for (auto& c : cases) {
        auto ms = benchMs([&]() {
            if (c.nested) {
                BenchNested obj; obj.fromJson(c.json);
                volatile auto s = obj.toJson(); (void)s;
            } else {
                BenchFlat obj; obj.fromJson(c.json);
                volatile auto s = obj.toJson(); (void)s;
            }
        }, c.iters);
        record("Roundtrip", c.name, c.size, ms, c.iters, c.json.size());
    }
}

// ============================================================
// 4. DOM benchmarks (object construction)
// ============================================================

static void benchDOM() {
    // DOM-Build: construct objects and serialize (measures write-side DOM perf)
    {
        int iters = 10000;
        auto ms = benchMs([&]() {
            BenchFlat obj;
            obj.name = "TestUser";
            obj.age = 30;
            obj.height = 175.5;
            obj.weight = 72.0f;
            obj.active = true;
            obj.id = 12345;
            obj.tags = {"c++", "json", "benchmark"};
            obj.scores = {95, 88, 76, 92, 81};
            volatile auto s = obj.toJson();
            (void)s;
        }, iters);
        record("DOM", "Build-Flat", "Small", ms, iters, 0);
    }

    // DOM-Build-Nested: complex nested object construction
    {
        int iters = 5000;
        auto ms = benchMs([&]() {
            BenchNested obj;
            obj.department = "Engineering";
            obj.budget = 500000;
            obj.members = {"Alice", "Bob", "Charlie", "Diana", "Eve",
                           "Frank", "Grace", "Heidi", "Ivan", "Judy"};
            obj.projectCount = 10;
            volatile auto s = obj.toJson();
            (void)s;
        }, iters);
        record("DOM", "Build-Nested", "Medium", ms, iters, 0);
    }

    // DOM-DeepCopy: measure deep copy (JSON-based) performance
    {
        BenchFlat original;
        original.fromJson(genSmallJson(42));
        int iters = 5000;
        auto ms = benchMs([&]() {
            auto copy = original.deepCopy<BenchFlat>();
            volatile auto s = copy.toJson();
            (void)s;
        }, iters);
        record("DOM", "DeepCopy-Small", "Small", ms, iters, 0);
    }

    {
        BenchFlat original;
        original.fromJson(genLargeJson(42));
        int iters = 500;
        auto ms = benchMs([&]() {
            auto copy = original.deepCopy<BenchFlat>();
            volatile auto s = copy.toJson();
            (void)s;
        }, iters);
        record("DOM", "DeepCopy-Large", "Large", ms, iters, 0);
    }

    // DOM-MultiField: rapid set/get cycle
    {
        int iters = 10000;
        auto ms = benchMs([&]() {
            BenchFlat obj;
            obj.name = "test";
            obj.age = 1; obj.height = 1.0; obj.weight = 1.0f;
            obj.active = true; obj.id = 1;
            obj.tags = {"a", "b", "c", "d", "e", "f", "g", "h"};
            obj.scores = {1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16};
            auto json = obj.toJson();
            BenchFlat obj2;
            obj2.fromJson(json);
        }, iters);
        record("DOM", "SetGet-Cycle", "Small", ms, iters, 0);
    }
}

// ============================================================
// 5. RANDOM ACCESS benchmarks
// ============================================================

static void benchRandomAccess() {
    struct RACase {
        std::string name;
        std::string size;
        int numKeys;
        std::vector<const char*> pattern;
        int iters;
    };

    // We store key names persistently
    static std::vector<std::string> keyStore;
    auto makeKeys = [](int n) -> std::vector<const char*> {
        std::vector<const char*> result;
        size_t base = keyStore.size();
        for (int i = 0; i < n; ++i) {
            std::ostringstream o;
            o << "key_" << std::setfill('0') << std::setw(3) << i;
            keyStore.push_back(o.str());
        }
        for (int i = 0; i < n; ++i) {
            result.push_back(keyStore[base + i].c_str());
        }
        return result;
    };

    auto allKeys5   = makeKeys(5);
    auto allKeys20  = makeKeys(20);
    auto allKeys100 = makeKeys(100);

    // Generate JSON objects
    std::string json5   = genFlatObject(5);
    std::string json20  = genFlatObject(20);
    std::string json100 = genFlatObject(100);

    // Helper: measure random access overhead (subtract parse baseline)
    auto measureRA = [](const std::string& json, const std::vector<const char*>& pattern, int iters) -> double {
        // baseline: parse only (empty key list)
        RandomAccessReader empty;
        empty.keysToRead = {};
        auto baseMs = benchMs([&]() { empty.fromJson(json); }, iters);

        // with access pattern
        RandomAccessReader reader;
        reader.keysToRead = pattern;
        auto totalMs = benchMs([&]() { reader.fromJson(json); }, iters);

        double accessMs = totalMs - baseMs;
        return accessMs > 0.01 ? accessMs : 0.01;
    };

    // Small object (5 keys)
    {
        auto first = std::vector<const char*>{allKeys5[0]};
        auto last  = std::vector<const char*>{allKeys5[4]};

        double msFirst = measureRA(json5, first, 20000);
        double msLast  = measureRA(json5, last,  20000);
        double msAll   = measureRA(json5, allKeys5, 20000);

        record("RandomAccess", "5keys-First",  "Tiny",  msFirst, 20000, json5.size());
        record("RandomAccess", "5keys-Last",   "Tiny",  msLast,  20000, json5.size());
        record("RandomAccess", "5keys-AllSeq", "Tiny",  msAll,   20000, json5.size());
    }

    // Medium object (20 keys)
    {
        auto first = std::vector<const char*>{allKeys20[0]};
        auto mid   = std::vector<const char*>{allKeys20[10]};
        auto last  = std::vector<const char*>{allKeys20[19]};
        // scatter pattern
        std::vector<const char*> scatter = {
            allKeys20[0], allKeys20[19], allKeys20[5], allKeys20[15], allKeys20[10],
            allKeys20[3], allKeys20[17], allKeys20[7], allKeys20[13], allKeys20[1]
        };

        double msFirst   = measureRA(json20, first,   10000);
        double msMid     = measureRA(json20, mid,     10000);
        double msLast    = measureRA(json20, last,    10000);
        double msScatter = measureRA(json20, scatter, 10000);

        record("RandomAccess", "20keys-First",   "Small",  msFirst,   10000, json20.size());
        record("RandomAccess", "20keys-Mid",     "Small",  msMid,     10000, json20.size());
        record("RandomAccess", "20keys-Last",    "Small",  msLast,    10000, json20.size());
        record("RandomAccess", "20keys-Scatter", "Small",  msScatter, 10000, json20.size());
    }

    // Large object (100 keys)
    {
        auto first = std::vector<const char*>{allKeys100[0]};
        auto mid   = std::vector<const char*>{allKeys100[50]};
        auto last  = std::vector<const char*>{allKeys100[99]};
        // worst-case scatter
        std::vector<const char*> worst;
        for (int i = 0; i < 20; ++i) {
            worst.push_back(allKeys100[99 - i]);
            if (i < 19) worst.push_back(allKeys100[i]);
        }

        double msFirst = measureRA(json100, first, 5000);
        double msMid   = measureRA(json100, mid,   5000);
        double msLast  = measureRA(json100, last,  5000);
        double msWorst = measureRA(json100, worst, 5000);

        record("RandomAccess", "100keys-First",   "Medium", msFirst, 5000, json100.size());
        record("RandomAccess", "100keys-Mid",     "Medium", msMid,   5000, json100.size());
        record("RandomAccess", "100keys-Last",    "Medium", msLast,  5000, json100.size());
        record("RandomAccess", "100keys-Worst",   "Medium", msWorst, 5000, json100.size());
    }
}

// ============================================================
// CSV output
// ============================================================

static void printCSV() {
    std::cout << "Backend,Category,Test,DataSize,TotalMs,OpsPerSec,MBperSec,DataBytes,Iterations" << std::endl;
    for (const auto& r : g_results) {
        std::cout << BACKEND << ","
                  << r.category << ","
                  << r.testName << ","
                  << r.dataSize << ","
                  << std::fixed << std::setprecision(3) << r.totalMs << ","
                  << std::setprecision(1) << r.opsPerSec << ","
                  << std::setprecision(2) << r.mbPerSec << ","
                  << r.dataBytes << ","
                  << r.iterations << std::endl;
    }
}

// Human-readable summary
static void printSummary() {
    std::cerr << "\n========================================" << std::endl;
    std::cerr << "  Benchmark Summary [" << BACKEND << "]" << std::endl;
    std::cerr << "========================================" << std::endl;

    std::string lastCat;
    for (const auto& r : g_results) {
        if (r.category != lastCat) {
            std::cerr << "\n--- " << r.category << " ---" << std::endl;
            lastCat = r.category;
        }
        std::cerr << "  " << std::left << std::setw(22) << r.testName
                  << std::right << std::setw(8) << r.dataSize
                  << "  " << std::fixed << std::setprecision(2)
                  << std::setw(10) << r.totalMs << " ms"
                  << "  " << std::setprecision(0) << std::setw(12) << r.opsPerSec << " ops/s";
        if (r.mbPerSec > 0)
            std::cerr << "  " << std::setprecision(1) << std::setw(8) << r.mbPerSec << " MB/s";
        std::cerr << std::endl;
    }
    std::cerr << std::endl;
}

// ============================================================
// Main
// ============================================================

int main() {
    std::cerr << "Running benchmarks with backend: " << BACKEND << std::endl;
    std::cerr << "Build config: "
#ifdef NDEBUG
              << "Release"
#else
              << "Debug (WARNING: results not representative!)"
#endif
              << std::endl;

    benchParse();
    benchSerialize();
    benchRoundtrip();
    benchDOM();
    benchRandomAccess();

    printCSV();
    printSummary();

    return 0;
}
