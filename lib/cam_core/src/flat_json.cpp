#include "flat_json.h"

#include <cctype>
#include <climits>
#include <cstdlib>

namespace cam {

namespace {

struct Reader {
    const std::string& s;
    size_t i = 0;
    explicit Reader(const std::string& text) : s(text) {}
    void space() {
        while (i < s.size() && isspace((unsigned char)s[i])) i++;
    }
    bool eat(char c) {
        space();
        if (i < s.size() && s[i] == c) {
            i++;
            return true;
        }
        return false;
    }
};

void appendUtf8(std::string& out, unsigned cp) {
    if (cp < 0x80) {
        out += (char)cp;
    } else if (cp < 0x800) {
        out += (char)(0xC0 | (cp >> 6));
        out += (char)(0x80 | (cp & 0x3F));
    } else {
        out += (char)(0xE0 | (cp >> 12));
        out += (char)(0x80 | ((cp >> 6) & 0x3F));
        out += (char)(0x80 | (cp & 0x3F));
    }
}

bool readString(Reader& r, std::string& out) {
    out.clear();
    if (!r.eat('"')) return false;
    while (r.i < r.s.size()) {
        char c = r.s[r.i++];
        if (c == '"') return true;
        if (c != '\\') {
            out += c;
            continue;
        }
        if (r.i >= r.s.size()) return false;
        char e = r.s[r.i++];
        switch (e) {
            case '"': out += '"'; break;
            case '\\': out += '\\'; break;
            case '/': out += '/'; break;
            case 'b': out += '\b'; break;
            case 'f': out += '\f'; break;
            case 'n': out += '\n'; break;
            case 'r': out += '\r'; break;
            case 't': out += '\t'; break;
            case 'u': {
                if (r.i + 4 > r.s.size()) return false;
                unsigned cp = 0;
                for (int k = 0; k < 4; k++) {
                    char h = r.s[r.i++];
                    cp <<= 4;
                    if (h >= '0' && h <= '9') cp |= (unsigned)(h - '0');
                    else if (h >= 'a' && h <= 'f') cp |= (unsigned)(h - 'a' + 10);
                    else if (h >= 'A' && h <= 'F') cp |= (unsigned)(h - 'A' + 10);
                    else return false;
                }
                appendUtf8(out, cp);  // (a surrogate pair is not joined: the settings have no such characters)
                break;
            }
            default: return false;
        }
    }
    return false;  // no closing quote
}

}  // namespace

bool FlatJson::parse(const std::string& text) {
    values_.clear();
    Reader r(text);
    if (!r.eat('{')) return false;
    if (!r.eat('}')) {
        for (;;) {
            std::string key;
            if (!readString(r, key) || !r.eat(':')) return false;
            r.space();
            Value v;
            if (r.i >= text.size()) return false;
            char c = text[r.i];
            if (c == '"') {
                v.kind = String;
                if (!readString(r, v.text)) return false;
            } else if (text.compare(r.i, 4, "true") == 0) {
                v.kind = Bool;
                v.flag = true;
                r.i += 4;
            } else if (text.compare(r.i, 5, "false") == 0) {
                v.kind = Bool;
                r.i += 5;
            } else if (text.compare(r.i, 4, "null") == 0) {
                v.kind = Null;
                r.i += 4;
            } else if (c == '-' || isdigit((unsigned char)c)) {
                v.kind = Number;
                size_t start = r.i;
                if (text[r.i] == '-') r.i++;
                size_t digits = 0;
                while (r.i < text.size() && isdigit((unsigned char)text[r.i])) {
                    r.i++;
                    digits++;
                }
                if (digits == 0) return false;
                if (r.i < text.size() && text[r.i] == '.') {
                    r.i++;
                    size_t fraction = 0;
                    while (r.i < text.size() && isdigit((unsigned char)text[r.i])) {
                        r.i++;
                        fraction++;
                    }
                    if (fraction == 0) return false;
                }
                if (r.i < text.size() && (text[r.i] == 'e' || text[r.i] == 'E')) {
                    r.i++;
                    if (r.i < text.size() && (text[r.i] == '+' || text[r.i] == '-')) r.i++;
                    size_t exponent = 0;
                    while (r.i < text.size() && isdigit((unsigned char)text[r.i])) {
                        r.i++;
                        exponent++;
                    }
                    if (exponent == 0) return false;
                }
                v.text = text.substr(start, r.i - start);
            } else {
                return false;  // an object or an array: nothing nested
            }
            values_[key] = v;
            if (r.eat(',')) continue;
            if (r.eat('}')) break;
            return false;
        }
    }
    r.space();
    return r.i == text.size();
}

bool FlatJson::getString(const std::string& key, std::string& out) const {
    auto it = values_.find(key);
    if (it == values_.end() || it->second.kind != String) return false;
    out = it->second.text;
    return true;
}

bool FlatJson::getInt(const std::string& key, long& out) const {
    auto it = values_.find(key);
    if (it == values_.end() || it->second.kind != Number) return false;
    const std::string& t = it->second.text;
    if (t.find_first_of(".eE") != std::string::npos) return false;  // a fraction or an exponent: not a whole number
    if (t.size() > 11) return false;
    long long v = atoll(t.c_str());
    if (v > INT_MAX || v < INT_MIN) return false;
    out = (long)v;
    return true;
}

bool FlatJson::getBool(const std::string& key, bool& out) const {
    auto it = values_.find(key);
    if (it == values_.end() || it->second.kind != Bool) return false;
    out = it->second.flag;
    return true;
}

}  // namespace cam
