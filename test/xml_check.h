// A very small well-formedness check for the XML that the device sends: the tags nest, every opened one is closed (self-closing tags, declarations and comments aside).
#pragma once
#include <string>
#include <vector>

namespace tst {

inline bool wellFormed(const std::string& x) {
    std::vector<std::string> stack;
    size_t i = 0;
    while (i < x.size()) {
        if (x[i] != '<') {
            i++;
            continue;
        }
        size_t end = x.find('>', i);
        if (end == std::string::npos) return false;
        std::string tag = x.substr(i + 1, end - i - 1);
        i = end + 1;
        if (tag.empty() || tag[0] == '?' || tag[0] == '!') continue;
        if (tag[0] == '/') {
            std::string name = tag.substr(1);
            if (stack.empty() || stack.back() != name) return false;
            stack.pop_back();
            continue;
        }
        if (tag.back() == '/') continue;
        std::string name = tag.substr(0, tag.find_first_of(" \t\r\n"));
        stack.push_back(name);
    }
    return stack.empty();
}

}  // namespace tst
