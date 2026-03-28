/**
 * BenchmarkTest.cpp - RapidJSON vs yyjson 성능 비교 벤치마크
 *
 * 측정 항목:
 * - 파싱 (JSON string -> 객체) 처리량 (MB/s)
 * - 직렬화 (객체 -> JSON string) 처리량 (MB/s)
 * - 라운드트립 (파싱 + 직렬화) 시간
 */

#include <gtest/gtest.h>
#include "../Jsonable.hpp"
#include <chrono>
#include <numeric>
#include <sstream>
#include <iomanip>

using namespace json;

// ========================================
// 벤치마크용 테스트 클래스
// ========================================

class BenchPerson : public Jsonable {
public:
    std::string name;
    int64_t age = 0;
    double height = 0.0;
    bool active = false;
    std::vector<std::string> hobbies;
    std::vector<int64_t> scores;

    void loadFromJson() override {
        name = getString("name");
        age = getInt64("age");
        height = getDouble("height");
        active = getBool("active");
        hobbies = getArray<std::string>("hobbies");
        scores = getArray<int64_t>("scores");
    }

    void saveToJson() override {
        setString("name", name);
        setInt64("age", age);
        setDouble("height", height);
        setBool("active", active);
        setArray("hobbies", hobbies);
        setArray("scores", scores);
    }
};

class BenchNested : public Jsonable {
public:
    std::string department;
    int64_t budget = 0;
    std::vector<std::string> members;

    void loadFromJson() override {
        department = getString("department");
        budget = getInt64("budget");
        members = getArray<std::string>("members");
    }

    void saveToJson() override {
        setString("department", department);
        setInt64("budget", budget);
        setArray("members", members);

        beginArray("projects");
        for (int i = 0; i < 5; ++i) {
            beginObject();
            setString("name", "Project_" + std::to_string(i));
            setInt64("priority", i + 1);
            setBool("active", i % 2 == 0);
            beginArray("tags");
            pushString("tag_a");
            pushString("tag_b");
            pushString("tag_c");
            endArray();
            endObject();
        }
        endArray();
    }
};

// ========================================
// 테스트 데이터 생성
// ========================================

static std::string generatePersonJson(int id) {
    std::ostringstream oss;
    oss << R"({"name":"Person_)" << id
        << R"(","age":)" << (20 + id % 50)
        << R"(,"height":)" << std::fixed << std::setprecision(1) << (150.0 + id % 50)
        << R"(,"active":)" << (id % 2 == 0 ? "true" : "false")
        << R"(,"hobbies":["reading","coding","gaming","hiking","cooking"])"
        << R"(,"scores":[85,92,78,96,88,73,91,84,77,95]})";
    return oss.str();
}

static std::string generateNestedJson(int id) {
    std::ostringstream oss;
    oss << R"({"department":"Dept_)" << id
        << R"(","budget":)" << (100000 + id * 1000)
        << R"(,"members":["Alice","Bob","Charlie","Diana","Eve"])"
        << R"(,"projects":[)";
    for (int i = 0; i < 5; ++i) {
        if (i > 0) oss << ",";
        oss << R"({"name":"Project_)" << i
            << R"(","priority":)" << (i + 1)
            << R"(,"active":)" << (i % 2 == 0 ? "true" : "false")
            << R"(,"tags":["tag_a","tag_b","tag_c"]})";
    }
    oss << "]}";
    return oss.str();
}

// ========================================
// 벤치마크 헬퍼
// ========================================

struct BenchResult {
    double parseMs;
    double serializeMs;
    double roundtripMs;
    double parseMBps;
    double serializeMBps;
    size_t dataBytes;
    int iterations;
};

template<typename T>
BenchResult runBenchmark(const std::vector<std::string>& jsonInputs, int iterations) {
    // 총 데이터 크기 계산
    size_t totalBytes = 0;
    for (const auto& s : jsonInputs) totalBytes += s.size();

    // 워밍업 (3회)
    for (int w = 0; w < 3; ++w) {
        for (const auto& input : jsonInputs) {
            T obj;
            obj.fromJson(input);
            volatile auto s = obj.toJson();
            (void)s;
        }
    }

    // 파싱 벤치마크
    auto parseStart = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < iterations; ++i) {
        for (const auto& input : jsonInputs) {
            T obj;
            obj.fromJson(input);
        }
    }
    auto parseEnd = std::chrono::high_resolution_clock::now();

    // 직렬화 벤치마크 (사전 파싱된 객체 사용)
    std::vector<T> objects(jsonInputs.size());
    for (size_t i = 0; i < jsonInputs.size(); ++i) {
        objects[i].fromJson(jsonInputs[i]);
    }

    auto serStart = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < iterations; ++i) {
        for (auto& obj : objects) {
            volatile auto s = obj.toJson();
            (void)s;
        }
    }
    auto serEnd = std::chrono::high_resolution_clock::now();

    // 라운드트립 벤치마크
    auto rtStart = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < iterations; ++i) {
        for (const auto& input : jsonInputs) {
            T obj;
            obj.fromJson(input);
            volatile auto s = obj.toJson();
            (void)s;
        }
    }
    auto rtEnd = std::chrono::high_resolution_clock::now();

    double parseMs = std::chrono::duration<double, std::milli>(parseEnd - parseStart).count();
    double serMs = std::chrono::duration<double, std::milli>(serEnd - serStart).count();
    double rtMs = std::chrono::duration<double, std::milli>(rtEnd - rtStart).count();

    double totalMB = static_cast<double>(totalBytes * iterations) / (1024.0 * 1024.0);

    return {
        parseMs,
        serMs,
        rtMs,
        totalMB / (parseMs / 1000.0),
        totalMB / (serMs / 1000.0),
        totalBytes,
        iterations
    };
}

static void printResult(const char* label, const BenchResult& r) {
    std::cout << "\n=== " << label << " ===" << std::endl;
    std::cout << "  Data size: " << r.dataBytes << " bytes x " << r.iterations << " iterations" << std::endl;
    std::cout << "  Parse:     " << std::fixed << std::setprecision(2)
              << r.parseMs << " ms (" << r.parseMBps << " MB/s)" << std::endl;
    std::cout << "  Serialize: " << r.serializeMs << " ms (" << r.serializeMBps << " MB/s)" << std::endl;
    std::cout << "  Roundtrip: " << r.roundtripMs << " ms" << std::endl;
}

// ========================================
// 벤치마크 테스트
// ========================================

class BenchmarkTest : public ::testing::Test {
protected:
    static constexpr int NUM_OBJECTS = 100;
    static constexpr int ITERATIONS = 500;
};

TEST_F(BenchmarkTest, SimpleObject_ParseSerialize) {
    std::vector<std::string> inputs;
    inputs.reserve(NUM_OBJECTS);
    for (int i = 0; i < NUM_OBJECTS; ++i) {
        inputs.push_back(generatePersonJson(i));
    }

    auto result = runBenchmark<BenchPerson>(inputs, ITERATIONS);

#ifdef JSONABLE_BACKEND_YYJSON
    printResult("SimpleObject [yyjson]", result);
#else
    printResult("SimpleObject [RapidJSON]", result);
#endif

    // 기본 정합성 확인
    EXPECT_GT(result.parseMBps, 0.0);
    EXPECT_GT(result.serializeMBps, 0.0);
}

TEST_F(BenchmarkTest, NestedObject_ParseSerialize) {
    std::vector<std::string> inputs;
    inputs.reserve(NUM_OBJECTS);
    for (int i = 0; i < NUM_OBJECTS; ++i) {
        inputs.push_back(generateNestedJson(i));
    }

    auto result = runBenchmark<BenchNested>(inputs, ITERATIONS);

#ifdef JSONABLE_BACKEND_YYJSON
    printResult("NestedObject [yyjson]", result);
#else
    printResult("NestedObject [RapidJSON]", result);
#endif

    EXPECT_GT(result.parseMBps, 0.0);
    EXPECT_GT(result.serializeMBps, 0.0);
}

TEST_F(BenchmarkTest, LargePayload_ParseSerialize) {
    // 큰 배열을 가진 객체
    std::ostringstream oss;
    oss << R"({"name":"LargeTest","age":30,"height":175.5,"active":true,"hobbies":[)";
    for (int i = 0; i < 200; ++i) {
        if (i > 0) oss << ",";
        oss << R"("hobby_)" << i << R"(")";
    }
    oss << R"(],"scores":[)";
    for (int i = 0; i < 500; ++i) {
        if (i > 0) oss << ",";
        oss << (50 + i % 50);
    }
    oss << "]}";

    std::vector<std::string> inputs = { oss.str() };
    auto result = runBenchmark<BenchPerson>(inputs, ITERATIONS * 10);

#ifdef JSONABLE_BACKEND_YYJSON
    printResult("LargePayload [yyjson]", result);
#else
    printResult("LargePayload [RapidJSON]", result);
#endif

    EXPECT_GT(result.parseMBps, 0.0);
    EXPECT_GT(result.serializeMBps, 0.0);
}

// ========================================
// 랜덤 액세스 벤치마크
// ========================================
//
// yyjson mutable API는 배열/객체를 링크드 리스트로 저장하므로
// 키 기반 랜덤 접근(getString, getInt64 등)이 O(n) 선형 탐색이 된다.
// RapidJSON은 해시맵은 아니지만 연속 메모리 배열이라 캐시 효율이 좋다.
// 이 벤치마크는 그 차이를 Small/Medium/Large 스케일로 측정한다.

static std::string generateSmallObj() {
    return R"({"a":"alpha","b":42,"c":3.14,"d":true,"e":"end"})";
}

static std::string generateMediumObj() {
    std::ostringstream oss;
    oss << "{";
    for (int i = 0; i < 20; ++i) {
        if (i > 0) oss << ",";
        oss << "\"field_" << i << "\":";
        switch (i % 4) {
            case 0: oss << "\"str_" << i << "\""; break;
            case 1: oss << (i * 100); break;
            case 2: oss << std::fixed << std::setprecision(2) << (i * 1.11); break;
            case 3: oss << (i % 2 == 0 ? "true" : "false"); break;
        }
    }
    oss << "}";
    return oss.str();
}

static std::string generateLargeObj() {
    std::ostringstream oss;
    oss << "{";
    for (int i = 0; i < 100; ++i) {
        if (i > 0) oss << ",";
        oss << "\"key_" << std::setfill('0') << std::setw(3) << i << "\":";
        switch (i % 4) {
            case 0: oss << "\"value_" << i << "\""; break;
            case 1: oss << (i * 1000 + 7); break;
            case 2: oss << std::fixed << std::setprecision(4) << (i * 0.1234); break;
            case 3: oss << (i % 3 == 0 ? "true" : "false"); break;
        }
    }
    oss << "}";
    return oss.str();
}

class RandomAccessReader : public Jsonable {
public:
    std::vector<const char*> keysToRead;
    std::string strResult;
    int64_t intResult = 0;
    double dblResult = 0.0;
    bool boolResult = false;

    void loadFromJson() override {
        for (const auto* key : keysToRead) {
            strResult = getString(key, "");
            intResult += getInt64(key, 0);
            dblResult += getDouble(key, 0.0);
            boolResult = getBool(key, false);
        }
    }

    void saveToJson() override { setString("dummy", "x"); }
};

struct RandomAccessResult {
    double totalMs;
    double perAccessNs;
    int totalAccesses;
    size_t jsonBytes;
    int numKeys;
    const char* label;
};

static void printRandomAccessResult(const RandomAccessResult& r) {
    std::cout << "\n=== " << r.label << " ===" << std::endl;
    std::cout << "  JSON size:   " << r.jsonBytes << " bytes, " << r.numKeys << " keys" << std::endl;
    std::cout << "  Accesses:    " << r.totalAccesses << " total" << std::endl;
    std::cout << "  Total:       " << std::fixed << std::setprecision(2) << r.totalMs << " ms" << std::endl;
    std::cout << "  Per access:  " << std::setprecision(1) << r.perAccessNs << " ns" << std::endl;
}

static RandomAccessResult measureRandomAccess(
    const std::string& json,
    const std::vector<const char*>& accessPattern,
    int iterations,
    const char* label)
{
    RandomAccessReader reader;
    reader.keysToRead = accessPattern;

    for (int w = 0; w < 3; ++w) reader.fromJson(json);

    // parse-only 기준선 (순수 액세스 비용 분리)
    RandomAccessReader emptyReader;
    emptyReader.keysToRead = {};

    auto baseStart = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < iterations; ++i) emptyReader.fromJson(json);
    auto baseEnd = std::chrono::high_resolution_clock::now();
    double baseMs = std::chrono::duration<double, std::milli>(baseEnd - baseStart).count();

    auto start = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < iterations; ++i) reader.fromJson(json);
    auto end = std::chrono::high_resolution_clock::now();
    double totalMs = std::chrono::duration<double, std::milli>(end - start).count();

    double accessMs = totalMs - baseMs;
    if (accessMs < 0.01) accessMs = 0.01;

    int accessesPerIter = static_cast<int>(accessPattern.size()) * 4;
    int totalAccesses = accessesPerIter * iterations;
    double perAccessNs = (accessMs * 1'000'000.0) / totalAccesses;

    return { accessMs, perAccessNs, totalAccesses, json.size(),
             static_cast<int>(accessPattern.size()), label };
}

TEST_F(BenchmarkTest, RandomAccess_Small) {
    std::string json = generateSmallObj();
    std::vector<const char*> firstKey = {"a"};
    std::vector<const char*> lastKey = {"e"};
    std::vector<const char*> allKeys = {"a", "b", "c", "d", "e"};
    std::vector<const char*> reverseRepeat = {"e", "d", "c", "b", "a", "e", "d", "c", "b", "a"};

    constexpr int ITERS = 50000;
#ifdef JSONABLE_BACKEND_YYJSON
    const char* tag = "yyjson";
#else
    const char* tag = "RapidJSON";
#endif
    auto label = [&](const char* sub) {
        static std::string buf;
        buf = std::string("Small(5keys) ") + sub + " [" + tag + "]";
        return buf.c_str();
    };

    auto r1 = measureRandomAccess(json, firstKey, ITERS, label("first"));
    auto r2 = measureRandomAccess(json, lastKey, ITERS, label("last"));
    auto r3 = measureRandomAccess(json, allKeys, ITERS, label("all-seq"));
    auto r4 = measureRandomAccess(json, reverseRepeat, ITERS, label("rev-repeat"));
    printRandomAccessResult(r1);
    printRandomAccessResult(r2);
    printRandomAccessResult(r3);
    printRandomAccessResult(r4);
    EXPECT_GT(r1.totalAccesses, 0);
}

TEST_F(BenchmarkTest, RandomAccess_Medium) {
    std::string json = generateMediumObj();
    std::vector<const char*> firstKey = {"field_0"};
    std::vector<const char*> midKey = {"field_10"};
    std::vector<const char*> lastKey = {"field_19"};
    std::vector<const char*> scatter = {
        "field_0", "field_19", "field_5", "field_15", "field_10",
        "field_3", "field_17", "field_7", "field_13", "field_1"
    };

    constexpr int ITERS = 20000;
#ifdef JSONABLE_BACKEND_YYJSON
    const char* tag = "yyjson";
#else
    const char* tag = "RapidJSON";
#endif
    auto label = [&](const char* sub) {
        static std::string buf;
        buf = std::string("Medium(20keys) ") + sub + " [" + tag + "]";
        return buf.c_str();
    };

    auto r1 = measureRandomAccess(json, firstKey, ITERS, label("first"));
    auto r2 = measureRandomAccess(json, midKey, ITERS, label("mid"));
    auto r3 = measureRandomAccess(json, lastKey, ITERS, label("last"));
    auto r4 = measureRandomAccess(json, scatter, ITERS, label("scatter"));
    printRandomAccessResult(r1);
    printRandomAccessResult(r2);
    printRandomAccessResult(r3);
    printRandomAccessResult(r4);
    EXPECT_GT(r1.totalAccesses, 0);
}

TEST_F(BenchmarkTest, RandomAccess_Large) {
    std::string json = generateLargeObj();
    std::vector<const char*> firstKey = {"key_000"};
    std::vector<const char*> midKey = {"key_050"};
    std::vector<const char*> lastKey = {"key_099"};
    std::vector<const char*> worstCase = {
        "key_099", "key_000", "key_098", "key_001", "key_097",
        "key_002", "key_096", "key_003", "key_095", "key_004",
        "key_094", "key_005", "key_093", "key_006", "key_092",
        "key_007", "key_091", "key_008", "key_090", "key_009"
    };

    constexpr int ITERS = 10000;
#ifdef JSONABLE_BACKEND_YYJSON
    const char* tag = "yyjson";
#else
    const char* tag = "RapidJSON";
#endif
    auto label = [&](const char* sub) {
        static std::string buf;
        buf = std::string("Large(100keys) ") + sub + " [" + tag + "]";
        return buf.c_str();
    };

    auto r1 = measureRandomAccess(json, firstKey, ITERS, label("first"));
    auto r2 = measureRandomAccess(json, midKey, ITERS, label("mid"));
    auto r3 = measureRandomAccess(json, lastKey, ITERS, label("last"));
    auto r4 = measureRandomAccess(json, worstCase, ITERS, label("worst-scatter"));
    printRandomAccessResult(r1);
    printRandomAccessResult(r2);
    printRandomAccessResult(r3);
    printRandomAccessResult(r4);

    std::cout << "\n  [Position cost ratio] last/first: "
              << std::fixed << std::setprecision(2)
              << (r3.perAccessNs / r1.perAccessNs) << "x" << std::endl;

    EXPECT_GT(r1.totalAccesses, 0);
}
