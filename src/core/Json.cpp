#include "core/Json.hpp"

#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace kurokiri {

const JsonValue& JsonValue::nullValue() {
    static const JsonValue kNull;
    return kNull;
}

bool JsonValue::asBool(bool fallback) const {
    if (auto* p = std::get_if<bool>(&data_)) return *p;
    return fallback;
}

int JsonValue::asInt(int fallback) const {
    if (auto* p = std::get_if<double>(&data_)) return static_cast<int>(*p);
    return fallback;
}

float JsonValue::asFloat(float fallback) const {
    if (auto* p = std::get_if<double>(&data_)) return static_cast<float>(*p);
    return fallback;
}

double JsonValue::asDouble(double fallback) const {
    if (auto* p = std::get_if<double>(&data_)) return *p;
    return fallback;
}

const std::string& JsonValue::asString() const {
    static const std::string kEmpty;
    if (auto* p = std::get_if<std::string>(&data_)) return *p;
    return kEmpty;
}

std::string JsonValue::asStringOr(const std::string& fallback) const {
    if (auto* p = std::get_if<std::string>(&data_)) return *p;
    return fallback;
}

const JsonValue::Array& JsonValue::asArray() const {
    static const Array kEmpty;
    if (auto* p = std::get_if<Array>(&data_)) return *p;
    return kEmpty;
}

const JsonValue::Object& JsonValue::asObject() const {
    static const Object kEmpty;
    if (auto* p = std::get_if<Object>(&data_)) return *p;
    return kEmpty;
}

bool JsonValue::has(const std::string& key) const {
    if (auto* p = std::get_if<Object>(&data_)) {
        return p->find(key) != p->end();
    }
    return false;
}

const JsonValue& JsonValue::get(const std::string& key) const {
    if (auto* p = std::get_if<Object>(&data_)) {
        auto it = p->find(key);
        if (it != p->end()) return it->second;
    }
    return nullValue();
}

const JsonValue& JsonValue::at(std::size_t index) const {
    if (auto* p = std::get_if<Array>(&data_)) {
        if (index < p->size()) return (*p)[index];
    }
    return nullValue();
}

std::size_t JsonValue::size() const {
    if (auto* p = std::get_if<Array>(&data_)) return p->size();
    if (auto* p = std::get_if<Object>(&data_)) return p->size();
    return 0;
}

bool JsonParser::parseFile(const std::string& path, JsonValue& outValue, std::string* outError) {
    std::ifstream ifs(path);
    if (!ifs.is_open()) {
        if (outError) *outError = "Failed to open JSON file: " + path;
        return false;
    }
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return parseString(oss.str(), outValue, outError);
}

bool JsonParser::parseString(const std::string& jsonText, JsonValue& outValue, std::string* outError) {
    JsonParser parser(jsonText);
    parser.skipWhitespace();
    if (!parser.parseValue(outValue)) {
        if (outError) *outError = parser.error_;
        return false;
    }
    parser.skipWhitespace();
    if (parser.pos_ != parser.src_.size()) {
        if (outError) *outError = "Unexpected trailing characters at pos " + std::to_string(parser.pos_);
        return false;
    }
    return true;
}

void JsonParser::skipWhitespace() {
    while (pos_ < src_.size()) {
        unsigned char c = static_cast<unsigned char>(src_[pos_]);
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            ++pos_;
        } else {
            break;
        }
    }
}

void JsonParser::setError(const std::string& msg) {
    if (error_.empty()) {
        error_ = msg + " (at offset " + std::to_string(pos_) + ")";
    }
}

bool JsonParser::expect(char expected) {
    skipWhitespace();
    if (pos_ >= src_.size() || src_[pos_] != expected) {
        setError(std::string("Expected '") + expected + "'");
        return false;
    }
    ++pos_;
    return true;
}

bool JsonParser::parseValue(JsonValue& out) {
    skipWhitespace();
    if (pos_ >= src_.size()) {
        setError("Unexpected end of JSON input");
        return false;
    }
    char c = src_[pos_];
    if (c == '{') return parseObject(out);
    if (c == '[') return parseArray(out);
    if (c == '"') {
        std::string s;
        if (!parseStringLiteral(s)) return false;
        out = JsonValue(std::move(s));
        return true;
    }
    if (c == 't' && src_.compare(pos_, 4, "true") == 0) {
        pos_ += 4;
        out = JsonValue(true);
        return true;
    }
    if (c == 'f' && src_.compare(pos_, 5, "false") == 0) {
        pos_ += 5;
        out = JsonValue(false);
        return true;
    }
    if (c == 'n' && src_.compare(pos_, 4, "null") == 0) {
        pos_ += 4;
        out = JsonValue(nullptr);
        return true;
    }
    if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) {
        return parseNumber(out);
    }
    setError(std::string("Unexpected token '") + c + "'");
    return false;
}

bool JsonParser::parseObject(JsonValue& out) {
    if (!expect('{')) return false;
    JsonValue::Object obj;
    skipWhitespace();
    if (pos_ < src_.size() && src_[pos_] == '}') {
        ++pos_;
        out = JsonValue(std::move(obj));
        return true;
    }
    while (true) {
        skipWhitespace();
        std::string key;
        if (!parseStringLiteral(key)) return false;
        if (!expect(':')) return false;
        JsonValue val;
        if (!parseValue(val)) return false;
        obj[std::move(key)] = std::move(val);
        skipWhitespace();
        if (pos_ < src_.size() && src_[pos_] == ',') {
            ++pos_;
            continue;
        }
        if (pos_ < src_.size() && src_[pos_] == '}') {
            ++pos_;
            out = JsonValue(std::move(obj));
            return true;
        }
        setError("Expected ',' or '}' in object");
        return false;
    }
}

bool JsonParser::parseArray(JsonValue& out) {
    if (!expect('[')) return false;
    JsonValue::Array arr;
    skipWhitespace();
    if (pos_ < src_.size() && src_[pos_] == ']') {
        ++pos_;
        out = JsonValue(std::move(arr));
        return true;
    }
    while (true) {
        JsonValue val;
        if (!parseValue(val)) return false;
        arr.push_back(std::move(val));
        skipWhitespace();
        if (pos_ < src_.size() && src_[pos_] == ',') {
            ++pos_;
            continue;
        }
        if (pos_ < src_.size() && src_[pos_] == ']') {
            ++pos_;
            out = JsonValue(std::move(arr));
            return true;
        }
        setError("Expected ',' or ']' in array");
        return false;
    }
}

bool JsonParser::parseStringLiteral(std::string& out) {
    if (!expect('"')) return false;
    std::string result;
    while (pos_ < src_.size()) {
        char c = src_[pos_++];
        if (c == '"') {
            out = std::move(result);
            return true;
        }
        if (c == '\\') {
            if (pos_ >= src_.size()) {
                setError("Unterminated escape sequence");
                return false;
            }
            char esc = src_[pos_++];
            switch (esc) {
                case '"': result.push_back('"'); break;
                case '\\': result.push_back('\\'); break;
                case '/': result.push_back('/'); break;
                case 'b': result.push_back('\b'); break;
                case 'f': result.push_back('\f'); break;
                case 'n': result.push_back('\n'); break;
                case 'r': result.push_back('\r'); break;
                case 't': result.push_back('\t'); break;
                case 'u': {
                    if (pos_ + 4 > src_.size()) {
                        setError("Truncated \\u escape sequence");
                        return false;
                    }
                    uint32_t cp = 0;
                    for (int i = 0; i < 4; ++i) {
                        char h = src_[pos_++];
                        cp <<= 4;
                        if (h >= '0' && h <= '9') cp |= static_cast<uint32_t>(h - '0');
                        else if (h >= 'a' && h <= 'f') cp |= static_cast<uint32_t>(10 + (h - 'a'));
                        else if (h >= 'A' && h <= 'F') cp |= static_cast<uint32_t>(10 + (h - 'A'));
                        else {
                            setError("Invalid hex digit in \\u escape sequence");
                            return false;
                        }
                    }
                    if (cp >= 0xD800 && cp <= 0xDBFF && pos_ + 6 <= src_.size() &&
                        src_[pos_] == '\\' && src_[pos_ + 1] == 'u') {
                        pos_ += 6;
                        result.push_back('-');
                    } else if (cp == 0x2014 || cp == 0x2013) {
                        if (result.empty() || result.back() != ' ') result.push_back(' ');
                        result.push_back('-');
                        if (pos_ < src_.size() && src_[pos_] != ' ' && src_[pos_] != '"') {
                            result.push_back(' ');
                        }
                    } else if (cp == 0x2018 || cp == 0x2019) {
                        result.push_back('\'');
                    } else if (cp == 0x201C || cp == 0x201D) {
                        result.push_back('"');
                    } else if (cp == 0x2026) {
                        result.append("...");
                    } else if (cp >= 0x20 && cp <= 0x7E) {
                        result.push_back(static_cast<char>(cp));
                    } else if (cp == '\n' || cp == '\r' || cp == '\t') {
                        result.push_back(static_cast<char>(cp));
                    } else {
                        result.push_back('-');
                    }
                    break;
                }
                default: result.push_back(esc); break;
            }
        } else {
            result.push_back(c);
        }
    }
    setError("Unterminated string literal");
    return false;
}

bool JsonParser::parseNumber(JsonValue& out) {
    const char* start = src_.c_str() + pos_;
    char* end = nullptr;
    double val = std::strtod(start, &end);
    if (end == start) {
        setError("Invalid number");
        return false;
    }
    pos_ = static_cast<std::size_t>(end - src_.c_str());
    out = JsonValue(val);
    return true;
}

} // namespace kurokiri
