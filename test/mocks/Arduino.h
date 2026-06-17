#ifndef ARDUINO_H_MOCK
#define ARDUINO_H_MOCK

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <iostream>
#include <sstream>
#include <vector>
#include <algorithm>

#define PROGMEM
#define F(x) (x)

inline unsigned long mock_micros_val = 0;
inline unsigned long mock_millis_val = 0;
inline unsigned long micros() { return mock_micros_val; }
inline unsigned long millis() { return mock_millis_val; }

class String {
public:
    std::string _str;

    String() : _str() {}
    String(const char* s) : _str(s ? s : "") {}
    String(const std::string& s) : _str(s) {}
    String(const String& s) : _str(s._str) {}
    String(int val) : _str(std::to_string(val)) {}
    String(unsigned int val) : _str(std::to_string(val)) {}
    String(long val) : _str(std::to_string(val)) {}
    String(unsigned long val) : _str(std::to_string(val)) {}

    String& operator=(const String& rhs) { _str = rhs._str; return *this; }
    String& operator=(const char* s) { _str = s ? s : ""; return *this; }

    bool operator==(const String& rhs) const { return _str == rhs._str; }
    bool operator==(const char* rhs) const { return _str == (rhs ? rhs : ""); }
    bool operator!=(const String& rhs) const { return _str != rhs._str; }
    bool operator!=(const char* rhs) const { return _str != (rhs ? rhs : ""); }

    String operator+(const String& rhs) const { return String(_str + rhs._str); }
    String operator+(const char* rhs) const { return String(_str + (rhs ? rhs : "")); }
    String& operator+=(const String& rhs) { _str += rhs._str; return *this; }
    String& operator+=(char c) { _str += c; return *this; }

    friend String operator+(const char* lhs, const String& rhs) {
        return String(std::string(lhs ? lhs : "") + rhs._str);
    }

    unsigned int length() const { return _str.length(); }
    char charAt(unsigned int index) const { return _str.at(index); }
    void setCharAt(unsigned int index, char c) { _str[index] = c; }

    String substring(unsigned int beginIndex) const {
        if (beginIndex >= _str.size()) return String("");
        return String(_str.substr(beginIndex));
    }
    String substring(unsigned int beginIndex, unsigned int endIndex) const {
        if (beginIndex >= _str.size()) return String("");
        return String(_str.substr(beginIndex, endIndex - beginIndex));
    }

    int indexOf(const String& s, unsigned int fromIndex = 0) const {
        auto pos = _str.find(s._str, fromIndex);
        return pos == std::string::npos ? -1 : (int)pos;
    }
    int indexOf(const char* s, unsigned int fromIndex = 0) const {
        auto pos = _str.find(s, fromIndex);
        return pos == std::string::npos ? -1 : (int)pos;
    }

    void trim() {
        auto start = _str.find_first_not_of(" \t\r\n");
        auto end = _str.find_last_not_of(" \t\r\n");
        if (start == std::string::npos) { _str.clear(); return; }
        _str = _str.substr(start, end - start + 1);
    }

    bool isEmpty() const { return _str.empty(); }

    bool equalsIgnoreCase(const String& s) const {
        if (_str.size() != s._str.size()) return false;
        for (size_t i = 0; i < _str.size(); i++) {
            if (tolower(_str[i]) != tolower(s._str[i])) return false;
        }
        return true;
    }

    int toInt() const { return std::atoi(_str.c_str()); }
    const char* c_str() const { return _str.c_str(); }
};

// Minimal Serial mock
class MockSerial {
public:
    std::ostringstream output;
    void println(const char* s = "") { output << s << "\n"; }
    void println(const String& s) { output << s._str << "\n"; }
    void print(const char* s) { output << s; }
    void print(const String& s) { output << s._str; }
    void write(const uint8_t* buf, size_t len) {}
    void clearOutput() { output.str(""); output.clear(); }
    std::string getOutput() const { return output.str(); }
};

inline MockSerial Serial;
inline MockSerial Serial1;

// LinkedList (simplified)
template <typename T>
class LinkedList {
    std::vector<T> items;
public:
    LinkedList() {}
    int size() const { return items.size(); }
    void add(const T& item) { items.push_back(item); }
    T get(int index) const { return items.at(index); }
    void set(int index, const T& item) { items[index] = item; }
    void clear() { items.clear(); }
};

#endif // ARDUINO_H_MOCK
