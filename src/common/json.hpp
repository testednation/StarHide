#pragma once
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace sh {

struct JsonValue {
    enum Type { Null, Bool, Number, String, Array, Object };
    Type type = Null;
    bool bval = false;
    double nval = 0.0;
    int64_t ival = 0;
    bool is_int = false;
    std::string sval;
    std::vector<JsonValue> arr;
    std::vector<std::pair<std::string, JsonValue>> obj; // preserves insertion order

    static JsonValue make_null() { return JsonValue{}; }
    static JsonValue make_bool(bool b) { JsonValue v; v.type = Bool; v.bval = b; return v; }
    static JsonValue make_int(int64_t n) { JsonValue v; v.type = Number; v.ival = n; v.nval = (double)n; v.is_int = true; return v; }
    static JsonValue make_str(const std::string& s) { JsonValue v; v.type = String; v.sval = s; return v; }
    static JsonValue make_array() { JsonValue v; v.type = Array; return v; }
    static JsonValue make_object() { JsonValue v; v.type = Object; return v; }

    bool is_null() const { return type == Null; }
    bool is_bool() const { return type == Bool; }
    bool is_number() const { return type == Number; }
    bool is_string() const { return type == String; }
    bool is_array() const { return type == Array; }
    bool is_object() const { return type == Object; }

    const JsonValue* find(const std::string& key) const {
        if (type != Object) return nullptr;
        for (const auto& kv : obj) {
            if (kv.first == key) return &kv.second;
        }
        return nullptr;
    }

    JsonValue* find_mut(const std::string& key) {
        if (type != Object) return nullptr;
        for (auto& kv : obj) {
            if (kv.first == key) return &kv.second;
        }
        return nullptr;
    }

    void set(const std::string& key, JsonValue val) {
        if (type != Object) { type = Object; obj.clear(); }
        for (auto& kv : obj) {
            if (kv.first == key) { kv.second = std::move(val); return; }
        }
        obj.emplace_back(key, std::move(val));
    }

    std::string str(const std::string& key, const std::string& def = "") const {
        const JsonValue* v = find(key);
        return (v && v->is_string()) ? v->sval : def;
    }

    uint32_t u32(const std::string& key, uint32_t def = 0) const {
        const JsonValue* v = find(key);
        if (!v || !v->is_number()) return def;
        return v->is_int ? (uint32_t)v->ival : (uint32_t)v->nval;
    }

    bool boolean(const std::string& key, bool def = false) const {
        const JsonValue* v = find(key);
        return (v && v->is_bool()) ? v->bval : def;
    }
};

class JsonParser {
    const std::string& s_;
    size_t pos_ = 0;

    void skip_ws() {
        while (pos_ < s_.size()) {
            unsigned char c = (unsigned char)s_[pos_];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') { pos_++; continue; }
            if (pos_ + 2 < s_.size() && (unsigned char)s_[pos_] == 0xEF &&
                (unsigned char)s_[pos_+1] == 0xBB && (unsigned char)s_[pos_+2] == 0xBF) {
                pos_ += 3; continue;
            }
            break;
        }
    }

    bool parse_string(std::string& out, std::string& err) {
        if (pos_ >= s_.size() || s_[pos_] != '"') { err = "expected '\"'"; return false; }
        pos_++;
        out.clear();
        while (pos_ < s_.size()) {
            char c = s_[pos_++];
            if (c == '"') return true;
            if (c == '\\') {
                if (pos_ >= s_.size()) { err = "unterminated escape"; return false; }
                char e = s_[pos_++];
                switch (e) {
                    case '"': out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/': out.push_back('/'); break;
                    case 'b': out.push_back('\b'); break;
                    case 'f': out.push_back('\f'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    case 'u': {
                        if (pos_ + 4 > s_.size()) { err = "bad \\u escape"; return false; }
                        unsigned int cp = 0;
                        for (int i = 0; i < 4; ++i) {
                            char h = s_[pos_++];
                            cp <<= 4;
                            if (h >= '0' && h <= '9') cp |= (unsigned int)(h - '0');
                            else if (h >= 'a' && h <= 'f') cp |= (unsigned int)(h - 'a' + 10);
                            else if (h >= 'A' && h <= 'F') cp |= (unsigned int)(h - 'A' + 10);
                            else { err = "invalid hex in \\u"; return false; }
                        }
                        if (cp < 0x80) out.push_back((char)cp);
                        else if (cp < 0x800) {
                            out.push_back((char)(0xC0 | (cp >> 6)));
                            out.push_back((char)(0x80 | (cp & 0x3F)));
                        } else {
                            out.push_back((char)(0xE0 | (cp >> 12)));
                            out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
                            out.push_back((char)(0x80 | (cp & 0x3F)));
                        }
                        break;
                    }
                    default: out.push_back(e); break;
                }
            } else {
                out.push_back(c);
            }
        }
        err = "unterminated string";
        return false;
    }

    bool parse_value(JsonValue& out, std::string& err, int depth = 0) {
        if (depth > 64) { err = "max depth exceeded"; return false; }
        skip_ws();
        if (pos_ >= s_.size()) { err = "unexpected end of input"; return false; }
        char c = s_[pos_];
        if (c == '"') {
            out = JsonValue{};
            out.type = JsonValue::String;
            return parse_string(out.sval, err);
        }
        if (c == '{') {
            pos_++;
            out = JsonValue::make_object();
            skip_ws();
            if (pos_ < s_.size() && s_[pos_] == '}') { pos_++; return true; }
            while (pos_ < s_.size()) {
                skip_ws();
                std::string key;
                if (!parse_string(key, err)) return false;
                skip_ws();
                if (pos_ >= s_.size() || s_[pos_] != ':') { err = "expected ':'"; return false; }
                pos_++;
                JsonValue val;
                if (!parse_value(val, err, depth + 1)) return false;
                out.set(key, std::move(val));
                skip_ws();
                if (pos_ < s_.size() && s_[pos_] == ',') { pos_++; continue; }
                if (pos_ < s_.size() && s_[pos_] == '}') { pos_++; return true; }
                err = "expected ',' or '}'";
                return false;
            }
            err = "unterminated object";
            return false;
        }
        if (c == '[') {
            pos_++;
            out = JsonValue::make_array();
            skip_ws();
            if (pos_ < s_.size() && s_[pos_] == ']') { pos_++; return true; }
            while (pos_ < s_.size()) {
                JsonValue elem;
                if (!parse_value(elem, err, depth + 1)) return false;
                out.arr.push_back(std::move(elem));
                skip_ws();
                if (pos_ < s_.size() && s_[pos_] == ',') { pos_++; continue; }
                if (pos_ < s_.size() && s_[pos_] == ']') { pos_++; return true; }
                err = "expected ',' or ']'";
                return false;
            }
            err = "unterminated array";
            return false;
        }
        if (s_.compare(pos_, 4, "true") == 0) { pos_ += 4; out = JsonValue::make_bool(true); return true; }
        if (s_.compare(pos_, 5, "false") == 0) { pos_ += 5; out = JsonValue::make_bool(false); return true; }
        if (s_.compare(pos_, 4, "null") == 0) { pos_ += 4; out = JsonValue::make_null(); return true; }
        if (c == '-' || (c >= '0' && c <= '9')) {
            size_t start = pos_;
            if (s_[pos_] == '-') pos_++;
            while (pos_ < s_.size() && s_[pos_] >= '0' && s_[pos_] <= '9') pos_++;
            bool flt = false;
            if (pos_ < s_.size() && s_[pos_] == '.') {
                flt = true; pos_++;
                while (pos_ < s_.size() && s_[pos_] >= '0' && s_[pos_] <= '9') pos_++;
            }
            if (pos_ < s_.size() && (s_[pos_] == 'e' || s_[pos_] == 'E')) {
                flt = true; pos_++;
                if (pos_ < s_.size() && (s_[pos_] == '+' || s_[pos_] == '-')) pos_++;
                while (pos_ < s_.size() && s_[pos_] >= '0' && s_[pos_] <= '9') pos_++;
            }
            std::string num = s_.substr(start, pos_ - start);
            out = JsonValue{};
            out.type = JsonValue::Number;
            if (!flt) {
                out.is_int = true;
                out.ival = std::strtoll(num.c_str(), nullptr, 10);
                out.nval = (double)out.ival;
            } else {
                out.is_int = false;
                out.nval = std::strtod(num.c_str(), nullptr);
                out.ival = (int64_t)out.nval;
            }
            return true;
        }
        err = std::string("unexpected char '") + c + "'";
        return false;
    }

public:
    explicit JsonParser(const std::string& s) : s_(s) {}
    bool parse(JsonValue& out, std::string& err) {
        if (!parse_value(out, err)) return false;
        skip_ws();
        return true;
    }
};

inline std::string json_escape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 2);
    out.push_back('"');
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out.push_back((char)c);
                }
        }
    }
    out.push_back('"');
    return out;
}

inline void json_dump_impl(const JsonValue& v, std::string& out, int indent) {
    auto pad = [&](int n) { out.append((size_t)n, ' '); };
    switch (v.type) {
        case JsonValue::Null: out += "null"; break;
        case JsonValue::Bool: out += (v.bval ? "true" : "false"); break;
        case JsonValue::Number: {
            char buf[64];
            if (v.is_int) std::snprintf(buf, sizeof(buf), "%lld", (long long)v.ival);
            else std::snprintf(buf, sizeof(buf), "%.17g", v.nval);
            out += buf;
            break;
        }
        case JsonValue::String: out += json_escape(v.sval); break;
        case JsonValue::Array: {
            if (v.arr.empty()) { out += "[]"; break; }
            out += "[\n";
            for (size_t i = 0; i < v.arr.size(); ++i) {
                pad(indent + 2);
                json_dump_impl(v.arr[i], out, indent + 2);
                if (i + 1 < v.arr.size()) out += ",";
                out += "\n";
            }
            pad(indent);
            out += "]";
            break;
        }
        case JsonValue::Object: {
            if (v.obj.empty()) { out += "{}"; break; }
            out += "{\n";
            for (size_t i = 0; i < v.obj.size(); ++i) {
                pad(indent + 2);
                out += json_escape(v.obj[i].first);
                out += ": ";
                json_dump_impl(v.obj[i].second, out, indent + 2);
                if (i + 1 < v.obj.size()) out += ",";
                out += "\n";
            }
            pad(indent);
            out += "}";
            break;
        }
    }
}

inline std::string json_dump(const JsonValue& v) {
    std::string out;
    json_dump_impl(v, out, 0);
    out.push_back('\n');
    return out;
}

} // namespace sh
