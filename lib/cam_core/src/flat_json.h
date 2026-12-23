// A reader for one flat JSON object: strings, integers, booleans and null at the top level, nothing nested. It is what the settings of the page and the stored settings are.
#pragma once
#include <map>
#include <string>

namespace cam {

class FlatJson {
public:
    /// @return false if {@code text} is not one flat JSON object (nothing else may follow it)
    bool parse(const std::string& text);
    bool has(const std::string& key) const { return values_.count(key) != 0; }
    /// @return true if the key is there and its value is a string
    bool getString(const std::string& key, std::string& out) const;
    /// @return true if the key is there and its value is a whole number that fits a long
    bool getInt(const std::string& key, long& out) const;
    bool getBool(const std::string& key, bool& out) const;

private:
    enum Kind { String, Number, Bool, Null };
    struct Value {
        Kind kind = Null;
        std::string text;  // the string (unescaped) or the digits of the number
        bool flag = false;
    };
    std::map<std::string, Value> values_;
};

}  // namespace cam
