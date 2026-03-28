#pragma once

/**
 * JsonableBase.hpp - 기본 JSON 조작 구현 (완전 inline)
 *
 * 역할: JSON 백엔드 의존성 캡슐화 및 모든 기본 JSON 조작 제공
 *
 * 백엔드 선택:
 * - JSONABLE_BACKEND_YYJSON 정의 시: yyjson 사용
 * - 미정의 시: RapidJSON 사용 (기존 호환)
 */

#include <string>
#include <vector>
#include <optional>
#include <functional>
#include <cstdint>
#include <memory>
#include <type_traits>
#include <utility>
#include <cstring>

#ifdef JSONABLE_BACKEND_YYJSON
#include "yyjson/yyjson.h"
#else
#include <rapidjson/document.h>
#include <rapidjson/writer.h>
#include <rapidjson/stringbuffer.h>
#endif

namespace json {

template<typename T>
constexpr bool is_json_primitive_v = std::disjunction_v<
    std::is_same<T, std::string>,
    std::is_same<T, int>,
    std::is_same<T, int64_t>,
    std::is_same<T, double>,
    std::is_same<T, float>,
    std::is_same<T, bool>,
    std::is_same<T, uint32_t>,
    std::is_same<T, uint64_t>
>;

#ifdef JSONABLE_BACKEND_YYJSON

class JsonableBase {
private:
    yyjson_mut_doc* doc_;
    yyjson_mut_val* root_;

    struct JsonContext {
        yyjson_mut_val* current;
        bool isArray;
        std::string key;
    };
    std::vector<JsonContext> contextStack_;

    inline void initDoc() {
        doc_ = yyjson_mut_doc_new(nullptr);
        root_ = yyjson_mut_obj(doc_);
        yyjson_mut_doc_set_root(doc_, root_);
    }

    inline void freeDoc() {
        if (doc_) {
            yyjson_mut_doc_free(doc_);
            doc_ = nullptr;
            root_ = nullptr;
        }
    }

    static inline yyjson_mut_val* mutObjGet(yyjson_mut_val* obj, const char* key) {
        if (!obj || !yyjson_mut_is_obj(obj)) return nullptr;
        yyjson_mut_obj_iter iter;
        yyjson_mut_obj_iter_init(obj, &iter);
        yyjson_mut_val* k;
        while ((k = yyjson_mut_obj_iter_next(&iter))) {
            if (std::strcmp(yyjson_mut_get_str(k), key) == 0) {
                return yyjson_mut_obj_iter_get_val(k);
            }
        }
        return nullptr;
    }

    inline void objPut(yyjson_mut_val* obj, const char* key, yyjson_mut_val* val) {
        yyjson_mut_obj_iter iter;
        yyjson_mut_obj_iter_init(obj, &iter);
        yyjson_mut_val* k;
        while ((k = yyjson_mut_obj_iter_next(&iter))) {
            if (std::strcmp(yyjson_mut_get_str(k), key) == 0) {
                yyjson_mut_obj_iter_remove(&iter);
                break;
            }
        }
        yyjson_mut_val* kv = yyjson_mut_strcpy(doc_, key);
        yyjson_mut_obj_add(obj, kv, val);
    }

    inline void setValueInContext(const char* key, yyjson_mut_val* val) {
        if (contextStack_.empty()) {
            ensureObject();
            objPut(root_, key, val);
        } else {
            auto* current = getCurrentContext();
            if (contextStack_.back().isArray) {
                yyjson_mut_arr_append(current, val);
            } else {
                if (key && std::strlen(key) > 0) {
                    objPut(current, key, val);
                }
            }
        }
    }

protected:
    JsonableBase() : doc_(nullptr), root_(nullptr) { initDoc(); }
    virtual ~JsonableBase() { freeDoc(); }

    JsonableBase(const JsonableBase& other) : doc_(nullptr), root_(nullptr) {
        if (other.doc_) {
            doc_ = yyjson_mut_doc_mut_copy(other.doc_, nullptr);
            root_ = yyjson_mut_doc_get_root(doc_);
        } else { initDoc(); }
    }

    JsonableBase(JsonableBase&& other) noexcept
        : doc_(other.doc_), root_(other.root_), contextStack_(std::move(other.contextStack_)) {
        other.doc_ = nullptr; other.root_ = nullptr;
    }

    JsonableBase& operator=(const JsonableBase& other) {
        if (this != &other) {
            freeDoc();
            if (other.doc_) {
                doc_ = yyjson_mut_doc_mut_copy(other.doc_, nullptr);
                root_ = yyjson_mut_doc_get_root(doc_);
            } else { initDoc(); }
            contextStack_.clear();
        }
        return *this;
    }

    JsonableBase& operator=(JsonableBase&& other) noexcept {
        if (this != &other) {
            freeDoc();
            doc_ = other.doc_; root_ = other.root_;
            contextStack_ = std::move(other.contextStack_);
            other.doc_ = nullptr; other.root_ = nullptr;
        }
        return *this;
    }

public:
    // ========== 읽기 ==========

    inline std::string getString(const char* key, const std::string& defaultValue = "") const {
        yyjson_mut_val* val = mutObjGet(root_, key);
        if (val && yyjson_mut_is_str(val)) return yyjson_mut_get_str(val);
        return defaultValue;
    }

    inline int64_t getInt64(const char* key, int64_t defaultValue = 0) const {
        yyjson_mut_val* val = mutObjGet(root_, key);
        if (val && yyjson_mut_is_num(val)) {
            if (yyjson_mut_is_sint(val)) return yyjson_mut_get_sint(val);
            if (yyjson_mut_is_uint(val)) return static_cast<int64_t>(yyjson_mut_get_uint(val));
            if (yyjson_mut_is_real(val)) return static_cast<int64_t>(yyjson_mut_get_real(val));
        }
        return defaultValue;
    }

    inline double getDouble(const char* key, double defaultValue = 0.0) const {
        yyjson_mut_val* val = mutObjGet(root_, key);
        if (val && yyjson_mut_is_num(val)) {
            if (yyjson_mut_is_real(val)) return yyjson_mut_get_real(val);
            if (yyjson_mut_is_sint(val)) return static_cast<double>(yyjson_mut_get_sint(val));
            if (yyjson_mut_is_uint(val)) return static_cast<double>(yyjson_mut_get_uint(val));
        }
        return defaultValue;
    }

    inline float getFloat(const char* key, float defaultValue = 0.0f) const {
        return static_cast<float>(getDouble(key, static_cast<double>(defaultValue)));
    }

    inline bool getBool(const char* key, bool defaultValue = false) const {
        yyjson_mut_val* val = mutObjGet(root_, key);
        if (val && yyjson_mut_is_bool(val)) return yyjson_mut_get_bool(val);
        return defaultValue;
    }

    inline uint32_t getUInt32(const char* key, uint32_t defaultValue = 0) const {
        yyjson_mut_val* val = mutObjGet(root_, key);
        if (val && yyjson_mut_is_num(val)) {
            if (yyjson_mut_is_uint(val)) {
                uint64_t v = yyjson_mut_get_uint(val);
                return (v <= UINT32_MAX) ? static_cast<uint32_t>(v) : defaultValue;
            }
            if (yyjson_mut_is_sint(val)) {
                int64_t v = yyjson_mut_get_sint(val);
                return (v >= 0 && static_cast<uint64_t>(v) <= UINT32_MAX) ? static_cast<uint32_t>(v) : defaultValue;
            }
        }
        return defaultValue;
    }

    inline uint64_t getUInt64(const char* key, uint64_t defaultValue = 0) const {
        yyjson_mut_val* val = mutObjGet(root_, key);
        if (val && yyjson_mut_is_num(val)) {
            if (yyjson_mut_is_uint(val)) return yyjson_mut_get_uint(val);
            if (yyjson_mut_is_sint(val)) {
                int64_t v = yyjson_mut_get_sint(val);
                return (v >= 0) ? static_cast<uint64_t>(v) : defaultValue;
            }
        }
        return defaultValue;
    }

    // ========== 쓰기 ==========

    inline void setString(const char* key, const std::string& value) {
        setValueInContext(key, yyjson_mut_strcpy(doc_, value.c_str()));
    }

    inline void setInt64(const char* key, int64_t value) {
        setValueInContext(key, yyjson_mut_sint(doc_, value));
    }

    inline void setDouble(const char* key, double value) {
        setValueInContext(key, yyjson_mut_real(doc_, value));
    }

    inline void setFloat(const char* key, float value) {
        setDouble(key, static_cast<double>(value));
    }

    inline void setBool(const char* key, bool value) {
        setValueInContext(key, yyjson_mut_bool(doc_, value));
    }

    inline void setUInt32(const char* key, uint32_t value) {
        setValueInContext(key, yyjson_mut_uint(doc_, static_cast<uint64_t>(value)));
    }

    inline void setUInt64(const char* key, uint64_t value) {
        setValueInContext(key, yyjson_mut_uint(doc_, value));
    }

    // ========== 배열 ==========

    template<typename T>
    inline std::vector<T> getArray(const char* key) const {
        static_assert(is_json_primitive_v<T>, "Array elements must be JSON primitive types only");
        std::vector<T> result;
        yyjson_mut_val* arr = mutObjGet(root_, key);
        if (arr && yyjson_mut_is_arr(arr)) {
            yyjson_mut_arr_iter iter;
            yyjson_mut_arr_iter_init(arr, &iter);
            yyjson_mut_val* val;
            while ((val = yyjson_mut_arr_iter_next(&iter))) {
                result.push_back(convertFromMutVal<T>(val));
            }
        }
        return result;
    }

    template<typename T>
    inline void setArray(const char* key, const std::vector<T>& values) {
        static_assert(is_json_primitive_v<T>, "Array elements must be JSON primitive types only");
        ensureObject();
        yyjson_mut_val* arr = yyjson_mut_arr(doc_);
        for (const auto& v : values) yyjson_mut_arr_append(arr, convertToMutVal(v));
        objPut(root_, key, arr);
    }

    // ========== 존재 확인 ==========

    inline bool hasKey(const char* key) const { return mutObjGet(root_, key) != nullptr; }
    inline bool isArray(const char* key) const { auto* v = mutObjGet(root_, key); return v && yyjson_mut_is_arr(v); }
    inline bool isObject(const char* key) const { auto* v = mutObjGet(root_, key); return v && yyjson_mut_is_obj(v); }

    // ========== 순회 ==========

    inline void iterateArray(const char* key, std::function<void(size_t)> processor) const {
        yyjson_mut_val* arr = mutObjGet(root_, key);
        if (arr && yyjson_mut_is_arr(arr)) {
            size_t n = yyjson_mut_arr_size(arr);
            for (size_t i = 0; i < n; ++i) processor(i);
        }
    }

    inline void iterateObject(const char* key, std::function<void(const std::string&)> processor) const {
        yyjson_mut_val* obj = mutObjGet(root_, key);
        if (obj && yyjson_mut_is_obj(obj)) {
            yyjson_mut_obj_iter iter;
            yyjson_mut_obj_iter_init(obj, &iter);
            yyjson_mut_val* k;
            while ((k = yyjson_mut_obj_iter_next(&iter))) processor(yyjson_mut_get_str(k));
        }
    }

    // ========== Begin/End ==========

    inline void beginObject(const char* key = nullptr) {
        ensureObject();
        yyjson_mut_val* newObj = yyjson_mut_obj(doc_);
        if (contextStack_.empty()) {
            if (key) { objPut(root_, key, newObj); pushContext(newObj, false, key); }
            else { pushContext(root_, false, ""); }
        } else {
            auto* current = getCurrentContext();
            if (contextStack_.back().isArray) {
                yyjson_mut_arr_append(current, newObj);
                pushContext(newObj, false, "");
            } else if (key) {
                objPut(current, key, newObj);
                pushContext(newObj, false, key);
            }
        }
    }

    inline void endObject() {
        if (!contextStack_.empty() && !contextStack_.back().isArray) contextStack_.pop_back();
    }

    inline void beginArray(const char* key = nullptr) {
        ensureObject();
        yyjson_mut_val* newArr = yyjson_mut_arr(doc_);
        if (contextStack_.empty()) {
            if (key) { objPut(root_, key, newArr); pushContext(newArr, true, key); }
        } else {
            auto* current = getCurrentContext();
            if (contextStack_.back().isArray) {
                yyjson_mut_arr_append(current, newArr);
                pushContext(newArr, true, "");
            } else if (key) {
                objPut(current, key, newArr);
                pushContext(newArr, true, key);
            }
        }
    }

    inline void endArray() {
        if (!contextStack_.empty() && contextStack_.back().isArray) contextStack_.pop_back();
    }

    inline void pushString(const std::string& value) {
        auto* c = getCurrentContext();
        if (c && yyjson_mut_is_arr(c)) yyjson_mut_arr_append(c, yyjson_mut_strcpy(doc_, value.c_str()));
    }

    inline void pushInt64(int64_t value) {
        auto* c = getCurrentContext();
        if (c && yyjson_mut_is_arr(c)) yyjson_mut_arr_append(c, yyjson_mut_sint(doc_, value));
    }

    inline void pushDouble(double value) {
        auto* c = getCurrentContext();
        if (c && yyjson_mut_is_arr(c)) yyjson_mut_arr_append(c, yyjson_mut_real(doc_, value));
    }

    inline void pushBool(bool value) {
        auto* c = getCurrentContext();
        if (c && yyjson_mut_is_arr(c)) yyjson_mut_arr_append(c, yyjson_mut_bool(doc_, value));
    }

    inline void pushObject() {
        auto* c = getCurrentContext();
        if (c && yyjson_mut_is_arr(c)) {
            yyjson_mut_val* o = yyjson_mut_obj(doc_);
            yyjson_mut_arr_append(c, o);
            pushContext(o, false, "");
        }
    }

    inline void pushArray() {
        auto* c = getCurrentContext();
        if (c && yyjson_mut_is_arr(c)) {
            yyjson_mut_val* a = yyjson_mut_arr(doc_);
            yyjson_mut_arr_append(c, a);
            pushContext(a, true, "");
        }
    }

protected:
    inline void ensureObject() { if (!doc_) initDoc(); }

    inline yyjson_mut_val* getCurrentContext() {
        return contextStack_.empty() ? nullptr : contextStack_.back().current;
    }

    inline void pushContext(yyjson_mut_val* value, bool isArr, const std::string& key) {
        contextStack_.push_back({value, isArr, key});
    }

    inline std::string documentToString() const {
        if (!doc_) return "{}";
        size_t len = 0;
        char* json = yyjson_mut_write(doc_, 0, &len);
        if (!json) return "{}";
        std::string result(json, len);
        free(json);
        return result;
    }

    inline void parseFromString(const std::string& jsonStr) {
        yyjson_doc* idoc = yyjson_read(jsonStr.c_str(), jsonStr.size(), 0);
        if (idoc) {
            freeDoc();
            doc_ = yyjson_doc_mut_copy(idoc, nullptr);
            root_ = yyjson_mut_doc_get_root(doc_);
            yyjson_doc_free(idoc);
        } else {
            freeDoc();
            initDoc();
        }
        contextStack_.clear();
    }

    template<typename T>
    inline T convertFromMutVal(yyjson_mut_val* val) const {
        if constexpr (std::is_same_v<T, std::string>) {
            return yyjson_mut_is_str(val) ? yyjson_mut_get_str(val) : std::string{};
        } else if constexpr (std::is_same_v<T, int>) {
            if (!yyjson_mut_is_num(val)) return int{};
            if (yyjson_mut_is_sint(val)) return static_cast<int>(yyjson_mut_get_sint(val));
            if (yyjson_mut_is_uint(val)) return static_cast<int>(yyjson_mut_get_uint(val));
            return static_cast<int>(yyjson_mut_get_real(val));
        } else if constexpr (std::is_same_v<T, int64_t>) {
            if (!yyjson_mut_is_num(val)) return int64_t{};
            if (yyjson_mut_is_sint(val)) return yyjson_mut_get_sint(val);
            if (yyjson_mut_is_uint(val)) return static_cast<int64_t>(yyjson_mut_get_uint(val));
            return static_cast<int64_t>(yyjson_mut_get_real(val));
        } else if constexpr (std::is_same_v<T, double>) {
            if (!yyjson_mut_is_num(val)) return double{};
            if (yyjson_mut_is_real(val)) return yyjson_mut_get_real(val);
            if (yyjson_mut_is_sint(val)) return static_cast<double>(yyjson_mut_get_sint(val));
            return static_cast<double>(yyjson_mut_get_uint(val));
        } else if constexpr (std::is_same_v<T, float>) {
            if (!yyjson_mut_is_num(val)) return float{};
            if (yyjson_mut_is_real(val)) return static_cast<float>(yyjson_mut_get_real(val));
            if (yyjson_mut_is_sint(val)) return static_cast<float>(yyjson_mut_get_sint(val));
            return static_cast<float>(yyjson_mut_get_uint(val));
        } else if constexpr (std::is_same_v<T, bool>) {
            return yyjson_mut_is_bool(val) ? yyjson_mut_get_bool(val) : bool{};
        } else if constexpr (std::is_same_v<T, uint32_t>) {
            if (!yyjson_mut_is_num(val)) return uint32_t{};
            if (yyjson_mut_is_uint(val)) return static_cast<uint32_t>(yyjson_mut_get_uint(val));
            return static_cast<uint32_t>(yyjson_mut_get_sint(val));
        } else if constexpr (std::is_same_v<T, uint64_t>) {
            if (!yyjson_mut_is_num(val)) return uint64_t{};
            if (yyjson_mut_is_uint(val)) return yyjson_mut_get_uint(val);
            return static_cast<uint64_t>(yyjson_mut_get_sint(val));
        } else { return T{}; }
    }

    template<typename T>
    inline yyjson_mut_val* convertToMutVal(const T& item) const {
        auto* d = const_cast<yyjson_mut_doc*>(doc_);
        if constexpr (std::is_same_v<T, std::string>) return yyjson_mut_strcpy(d, item.c_str());
        else if constexpr (std::is_same_v<T, bool>) return yyjson_mut_bool(d, item);
        else if constexpr (std::is_same_v<T, double> || std::is_same_v<T, float>) return yyjson_mut_real(d, static_cast<double>(item));
        else if constexpr (std::is_same_v<T, uint32_t> || std::is_same_v<T, uint64_t>) return yyjson_mut_uint(d, static_cast<uint64_t>(item));
        else if constexpr (std::is_signed_v<T>) return yyjson_mut_sint(d, static_cast<int64_t>(item));
        else return yyjson_mut_null(d);
    }
};

#else // RapidJSON backend

class JsonableBase {
private:
    rapidjson::Document document_;
    struct JsonContext { rapidjson::Value* current; bool isArray; std::string key; };
    std::vector<JsonContext> contextStack_;

protected:
    JsonableBase() { document_.SetObject(); }
    virtual ~JsonableBase() = default;

    JsonableBase(const JsonableBase& other) : document_() {
        document_.CopyFrom(other.document_, document_.GetAllocator());
    }

    JsonableBase(JsonableBase&& other) noexcept
        : document_(std::move(other.document_)), contextStack_(std::move(other.contextStack_)) {}

    JsonableBase& operator=(const JsonableBase& other) {
        if (this != &other) { document_.CopyFrom(other.document_, document_.GetAllocator()); contextStack_.clear(); }
        return *this;
    }

    JsonableBase& operator=(JsonableBase&& other) noexcept {
        if (this != &other) { document_ = std::move(other.document_); contextStack_ = std::move(other.contextStack_); }
        return *this;
    }

public:
    inline std::string getString(const char* key, const std::string& defaultValue = "") const {
        if (document_.HasMember(key) && document_[key].IsString()) return document_[key].GetString();
        return defaultValue;
    }

    inline int64_t getInt64(const char* key, int64_t defaultValue = 0) const {
        if (document_.HasMember(key) && document_[key].IsNumber()) {
            const auto& value = document_[key];
            if (value.IsInt64()) return value.GetInt64();
            if (value.IsUint64()) return static_cast<int64_t>(value.GetUint64());
            if (value.IsInt()) return static_cast<int64_t>(value.GetInt());
            if (value.IsUint()) return static_cast<int64_t>(value.GetUint());
            if (value.IsDouble()) return static_cast<int64_t>(value.GetDouble());
        }
        return defaultValue;
    }

    inline double getDouble(const char* key, double defaultValue = 0.0) const {
        if (document_.HasMember(key) && document_[key].IsNumber()) return document_[key].GetDouble();
        return defaultValue;
    }

    inline float getFloat(const char* key, float defaultValue = 0.0f) const {
        return static_cast<float>(getDouble(key, static_cast<double>(defaultValue)));
    }

    inline bool getBool(const char* key, bool defaultValue = false) const {
        if (document_.HasMember(key) && document_[key].IsBool()) return document_[key].GetBool();
        return defaultValue;
    }

    inline uint32_t getUInt32(const char* key, uint32_t defaultValue = 0) const {
        if (document_.HasMember(key) && document_[key].IsNumber()) {
            const auto& value = document_[key];
            if (value.IsUint()) return value.GetUint();
            if (value.IsUint64()) { uint64_t val = value.GetUint64(); return (val <= UINT32_MAX) ? static_cast<uint32_t>(val) : defaultValue; }
            if (value.IsInt64()) { int64_t val = value.GetInt64(); return (val >= 0 && val <= UINT32_MAX) ? static_cast<uint32_t>(val) : defaultValue; }
        }
        return defaultValue;
    }

    inline uint64_t getUInt64(const char* key, uint64_t defaultValue = 0) const {
        if (document_.HasMember(key) && document_[key].IsNumber()) {
            const auto& value = document_[key];
            if (value.IsUint64()) return value.GetUint64();
            if (value.IsUint()) return static_cast<uint64_t>(value.GetUint());
            if (value.IsInt64()) { int64_t val = value.GetInt64(); return (val >= 0) ? static_cast<uint64_t>(val) : defaultValue; }
        }
        return defaultValue;
    }

    inline void setString(const char* key, const std::string& value) {
        auto& allocator = document_.GetAllocator();
        rapidjson::Value valueVal(value.c_str(), allocator);
        if (contextStack_.empty()) {
            ensureObject();
            if (document_.HasMember(key)) { document_[key] = std::move(valueVal); }
            else { rapidjson::Value keyVal(key, allocator); document_.AddMember(std::move(keyVal), std::move(valueVal), allocator); }
        } else {
            auto* current = getCurrentContext();
            if (contextStack_.back().isArray) { current->PushBack(std::move(valueVal), allocator); }
            else if (key && strlen(key) > 0) {
                if (current->HasMember(key)) { (*current)[key] = std::move(valueVal); }
                else { rapidjson::Value keyVal(key, allocator); current->AddMember(std::move(keyVal), std::move(valueVal), allocator); }
            }
        }
    }

    inline void setInt64(const char* key, int64_t value) {
        auto& allocator = document_.GetAllocator();
        rapidjson::Value valueVal(value);
        if (contextStack_.empty()) {
            ensureObject();
            if (document_.HasMember(key)) { document_[key] = std::move(valueVal); }
            else { rapidjson::Value keyVal(key, allocator); document_.AddMember(std::move(keyVal), std::move(valueVal), allocator); }
        } else {
            auto* current = getCurrentContext();
            if (contextStack_.back().isArray) { current->PushBack(std::move(valueVal), allocator); }
            else if (key && strlen(key) > 0) {
                if (current->HasMember(key)) { (*current)[key] = std::move(valueVal); }
                else { rapidjson::Value keyVal(key, allocator); current->AddMember(std::move(keyVal), std::move(valueVal), allocator); }
            }
        }
    }

    inline void setDouble(const char* key, double value) {
        auto& allocator = document_.GetAllocator();
        rapidjson::Value valueVal(value);
        if (contextStack_.empty()) {
            ensureObject();
            if (document_.HasMember(key)) { document_[key] = std::move(valueVal); }
            else { rapidjson::Value keyVal(key, allocator); document_.AddMember(std::move(keyVal), std::move(valueVal), allocator); }
        } else {
            auto* current = getCurrentContext();
            if (contextStack_.back().isArray) { current->PushBack(std::move(valueVal), allocator); }
            else if (key && strlen(key) > 0) {
                if (current->HasMember(key)) { (*current)[key] = std::move(valueVal); }
                else { rapidjson::Value keyVal(key, allocator); current->AddMember(std::move(keyVal), std::move(valueVal), allocator); }
            }
        }
    }

    inline void setFloat(const char* key, float value) { setDouble(key, static_cast<double>(value)); }

    inline void setBool(const char* key, bool value) {
        auto& allocator = document_.GetAllocator();
        rapidjson::Value valueVal(value);
        if (contextStack_.empty()) {
            ensureObject();
            if (document_.HasMember(key)) { document_[key] = std::move(valueVal); }
            else { rapidjson::Value keyVal(key, allocator); document_.AddMember(std::move(keyVal), std::move(valueVal), allocator); }
        } else {
            auto* current = getCurrentContext();
            if (contextStack_.back().isArray) { current->PushBack(std::move(valueVal), allocator); }
            else if (key && strlen(key) > 0) {
                if (current->HasMember(key)) { (*current)[key] = std::move(valueVal); }
                else { rapidjson::Value keyVal(key, allocator); current->AddMember(std::move(keyVal), std::move(valueVal), allocator); }
            }
        }
    }

    inline void setUInt32(const char* key, uint32_t value) {
        auto& allocator = document_.GetAllocator();
        rapidjson::Value valueVal(value);
        if (contextStack_.empty()) {
            ensureObject();
            if (document_.HasMember(key)) { document_[key] = std::move(valueVal); }
            else { rapidjson::Value keyVal(key, allocator); document_.AddMember(std::move(keyVal), std::move(valueVal), allocator); }
        } else {
            auto* current = getCurrentContext();
            if (contextStack_.back().isArray) { current->PushBack(std::move(valueVal), allocator); }
            else if (key && strlen(key) > 0) {
                if (current->HasMember(key)) { (*current)[key] = std::move(valueVal); }
                else { rapidjson::Value keyVal(key, allocator); current->AddMember(std::move(keyVal), std::move(valueVal), allocator); }
            }
        }
    }

    inline void setUInt64(const char* key, uint64_t value) {
        auto& allocator = document_.GetAllocator();
        rapidjson::Value valueVal(value);
        if (contextStack_.empty()) {
            ensureObject();
            if (document_.HasMember(key)) { document_[key] = std::move(valueVal); }
            else { rapidjson::Value keyVal(key, allocator); document_.AddMember(std::move(keyVal), std::move(valueVal), allocator); }
        } else {
            auto* current = getCurrentContext();
            if (contextStack_.back().isArray) { current->PushBack(std::move(valueVal), allocator); }
            else if (key && strlen(key) > 0) {
                if (current->HasMember(key)) { (*current)[key] = std::move(valueVal); }
                else { rapidjson::Value keyVal(key, allocator); current->AddMember(std::move(keyVal), std::move(valueVal), allocator); }
            }
        }
    }

    template<typename T>
    inline std::vector<T> getArray(const char* key) const {
        static_assert(is_json_primitive_v<T>, "Array elements must be JSON primitive types only");
        std::vector<T> result;
        if (document_.HasMember(key) && document_[key].IsArray()) {
            for (const auto& element : document_[key].GetArray()) result.push_back(convertFromValue<T>(element));
        }
        return result;
    }

    template<typename T>
    inline void setArray(const char* key, const std::vector<T>& values) {
        static_assert(is_json_primitive_v<T>, "Array elements must be JSON primitive types only");
        ensureObject();
        rapidjson::Value array(rapidjson::kArrayType);
        auto& allocator = document_.GetAllocator();
        for (const auto& value : values) array.PushBack(convertToValue(value), allocator);
        if (document_.HasMember(key)) { document_[key] = std::move(array); }
        else { document_.AddMember(rapidjson::Value(key, allocator), std::move(array), allocator); }
    }

    inline bool hasKey(const char* key) const { return document_.HasMember(key); }
    inline bool isArray(const char* key) const { return document_.HasMember(key) && document_[key].IsArray(); }
    inline bool isObject(const char* key) const { return document_.HasMember(key) && document_[key].IsObject(); }

    inline void iterateArray(const char* key, std::function<void(size_t)> processor) const {
        if (document_.HasMember(key) && document_[key].IsArray()) {
            for (size_t i = 0; i < document_[key].Size(); ++i) processor(i);
        }
    }

    inline void iterateObject(const char* key, std::function<void(const std::string&)> processor) const {
        if (document_.HasMember(key) && document_[key].IsObject()) {
            const auto& obj = document_[key];
            for (auto it = obj.MemberBegin(); it != obj.MemberEnd(); ++it) processor(it->name.GetString());
        }
    }

    inline void beginObject(const char* key = nullptr) {
        ensureObject();
        auto& allocator = document_.GetAllocator();
        rapidjson::Value* targetObject = nullptr;
        if (contextStack_.empty()) {
            if (key) {
                rapidjson::Value newObj(rapidjson::kObjectType);
                rapidjson::Value keyVal(key, allocator);
                document_.AddMember(keyVal, newObj, allocator);
                targetObject = &document_[key];
            } else { targetObject = &document_; }
        } else {
            auto* current = getCurrentContext();
            rapidjson::Value newObj(rapidjson::kObjectType);
            if (contextStack_.back().isArray) {
                current->PushBack(newObj, allocator);
                targetObject = &(*current)[current->Size() - 1];
            } else if (key) {
                rapidjson::Value keyVal(key, allocator);
                current->AddMember(keyVal, newObj, allocator);
                targetObject = &(*current)[key];
            }
        }
        if (targetObject) pushContext(targetObject, false, key ? key : "");
    }

    inline void endObject() { if (!contextStack_.empty() && !contextStack_.back().isArray) contextStack_.pop_back(); }

    inline void beginArray(const char* key = nullptr) {
        ensureObject();
        auto& allocator = document_.GetAllocator();
        rapidjson::Value* targetArray = nullptr;
        if (contextStack_.empty()) {
            if (key) {
                rapidjson::Value newArray(rapidjson::kArrayType);
                rapidjson::Value keyVal(key, allocator);
                document_.AddMember(keyVal, newArray, allocator);
                targetArray = &document_[key];
            }
        } else {
            auto* current = getCurrentContext();
            rapidjson::Value newArray(rapidjson::kArrayType);
            if (contextStack_.back().isArray) {
                current->PushBack(newArray, allocator);
                targetArray = &(*current)[current->Size() - 1];
            } else if (key) {
                rapidjson::Value keyVal(key, allocator);
                current->AddMember(keyVal, newArray, allocator);
                targetArray = &(*current)[key];
            }
        }
        if (targetArray) pushContext(targetArray, true, key ? key : "");
    }

    inline void endArray() { if (!contextStack_.empty() && contextStack_.back().isArray) contextStack_.pop_back(); }

    inline void pushString(const std::string& value) {
        auto* c = getCurrentContext();
        if (c && c->IsArray()) { auto& a = document_.GetAllocator(); rapidjson::Value v(value.c_str(), a); c->PushBack(v, a); }
    }

    inline void pushInt64(int64_t value) {
        auto* c = getCurrentContext();
        if (c && c->IsArray()) { auto& a = document_.GetAllocator(); rapidjson::Value v(value); c->PushBack(v, a); }
    }

    inline void pushDouble(double value) {
        auto* c = getCurrentContext();
        if (c && c->IsArray()) { auto& a = document_.GetAllocator(); rapidjson::Value v(value); c->PushBack(v, a); }
    }

    inline void pushBool(bool value) {
        auto* c = getCurrentContext();
        if (c && c->IsArray()) { auto& a = document_.GetAllocator(); rapidjson::Value v(value); c->PushBack(v, a); }
    }

    inline void pushObject() {
        auto* c = getCurrentContext();
        if (c && c->IsArray()) {
            auto& a = document_.GetAllocator();
            rapidjson::Value o(rapidjson::kObjectType);
            c->PushBack(o, a);
            pushContext(&(*c)[c->Size() - 1], false, "");
        }
    }

    inline void pushArray() {
        auto* c = getCurrentContext();
        if (c && c->IsArray()) {
            auto& a = document_.GetAllocator();
            rapidjson::Value arr(rapidjson::kArrayType);
            c->PushBack(arr, a);
            pushContext(&(*c)[c->Size() - 1], true, "");
        }
    }

protected:
    inline void ensureObject() { if (!document_.IsObject()) document_.SetObject(); }

    inline rapidjson::Value* getCurrentContext() {
        return contextStack_.empty() ? nullptr : contextStack_.back().current;
    }

    inline void pushContext(rapidjson::Value* value, bool isArr, const std::string& key) {
        contextStack_.push_back({value, isArr, key});
    }

    inline std::string documentToString() const {
        rapidjson::StringBuffer buffer;
        rapidjson::Writer<rapidjson::StringBuffer> writer(buffer);
        document_.Accept(writer);
        return buffer.GetString();
    }

    inline void parseFromString(const std::string& jsonStr) {
        document_.Parse(jsonStr.c_str());
        contextStack_.clear();
    }

    template<typename T>
    inline T convertFromValue(const rapidjson::Value& value) const {
        if constexpr (std::is_same_v<T, std::string>) return value.IsString() ? value.GetString() : std::string{};
        else if constexpr (std::is_same_v<T, int>) return value.IsNumber() ? static_cast<int>(value.GetInt64()) : int{};
        else if constexpr (std::is_same_v<T, int64_t>) return value.IsNumber() ? value.GetInt64() : int64_t{};
        else if constexpr (std::is_same_v<T, double>) return value.IsNumber() ? value.GetDouble() : double{};
        else if constexpr (std::is_same_v<T, float>) return value.IsNumber() ? static_cast<float>(value.GetDouble()) : float{};
        else if constexpr (std::is_same_v<T, bool>) return value.IsBool() ? value.GetBool() : bool{};
        else if constexpr (std::is_same_v<T, uint32_t>) return value.IsNumber() ? static_cast<uint32_t>(value.GetUint64()) : uint32_t{};
        else if constexpr (std::is_same_v<T, uint64_t>) return value.IsNumber() ? value.GetUint64() : uint64_t{};
        else return T{};
    }

    template<typename T>
    inline rapidjson::Value convertToValue(const T& item) const {
        auto& allocator = const_cast<rapidjson::Document&>(document_).GetAllocator();
        if constexpr (std::is_same_v<T, std::string>) return rapidjson::Value(item.c_str(), allocator);
        else if constexpr (std::is_arithmetic_v<T>) return rapidjson::Value(item);
        else return rapidjson::Value{};
    }
};

#endif // JSONABLE_BACKEND_YYJSON

} // namespace json
