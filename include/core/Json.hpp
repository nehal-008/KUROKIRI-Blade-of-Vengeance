#pragma once

#include <map>
#include <string>
#include <variant>
#include <vector>

namespace kurokiri {

class JsonValue {
public:
    using Array = std::vector<JsonValue>;
    using Object = std::map<std::string, JsonValue>;
    using Storage = std::variant<std::nullptr_t, bool, double, std::string, Array, Object>;

    JsonValue() : data_(nullptr) {}
    explicit JsonValue(std::nullptr_t) : data_(nullptr) {}
    explicit JsonValue(bool b) : data_(b) {}
    explicit JsonValue(double n) : data_(n) {}
    explicit JsonValue(std::string s) : data_(std::move(s)) {}
    explicit JsonValue(Array a) : data_(std::move(a)) {}
    explicit JsonValue(Object o) : data_(std::move(o)) {}

    bool isNull() const { return std::holds_alternative<std::nullptr_t>(data_); }
    bool isBool() const { return std::holds_alternative<bool>(data_); }
    bool isNumber() const { return std::holds_alternative<double>(data_); }
    bool isString() const { return std::holds_alternative<std::string>(data_); }
    bool isArray() const { return std::holds_alternative<Array>(data_); }
    bool isObject() const { return std::holds_alternative<Object>(data_); }

    bool asBool(bool fallback = false) const;
    int asInt(int fallback = 0) const;
    float asFloat(float fallback = 0.0f) const;
    double asDouble(double fallback = 0.0) const;
    const std::string& asString() const;
    std::string asStringOr(const std::string& fallback) const;
    const Array& asArray() const;
    const Object& asObject() const;

    bool has(const std::string& key) const;
    const JsonValue& get(const std::string& key) const;
    const JsonValue& at(std::size_t index) const;
    std::size_t size() const;

    static const JsonValue& nullValue();

private:
    Storage data_;
};

class JsonParser {
public:
    static bool parseFile(const std::string& path, JsonValue& outValue, std::string* outError = nullptr);
    static bool parseString(const std::string& jsonText, JsonValue& outValue, std::string* outError = nullptr);

private:
    explicit JsonParser(const std::string& src) : src_(src), pos_(0) {}

    void skipWhitespace();
    bool parseValue(JsonValue& out);
    bool parseObject(JsonValue& out);
    bool parseArray(JsonValue& out);
    bool parseStringLiteral(std::string& out);
    bool parseNumber(JsonValue& out);
    bool expect(char expected);
    void setError(const std::string& msg);

    const std::string& src_;
    std::size_t pos_;
    std::string error_;
};

} // namespace kurokiri
