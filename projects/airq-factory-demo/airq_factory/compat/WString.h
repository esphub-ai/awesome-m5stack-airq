// SPDX-License-Identifier: MIT
// Arduino String, backed by std::string. Only the members AirQUserDemo, EzData and ArduinoJson use.
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include <string>

class String {
public:
    String() = default;
    String(const char *text) : _s(text ? text : "") {}
    String(const String &) = default;
    String(String &&) = default;
    explicit String(char c) : _s(1, c) {}
    explicit String(int value, unsigned char base = 10) : String((long long)value, base) {}
    explicit String(unsigned int value, unsigned char base = 10) : String((unsigned long long)value, base) {}
    explicit String(long value, unsigned char base = 10) : String((long long)value, base) {}
    explicit String(unsigned long value, unsigned char base = 10) : String((unsigned long long)value, base) {}
    explicit String(long long value, unsigned char base = 10);
    explicit String(unsigned long long value, unsigned char base = 10);
    explicit String(float value, unsigned int decimals = 2) : String((double)value, decimals) {}
    explicit String(double value, unsigned int decimals = 2);

    String &operator=(const String &) = default;
    String &operator=(String &&) = default;
    String &operator=(const char *text)
    {
        _s = text ? text : "";
        return *this;
    }

    // LovyanGFX only takes String overloads when ARDUINO is defined; it takes const char * here.
    operator const char *() const { return _s.c_str(); }

    const char *c_str() const { return _s.c_str(); }
    unsigned int length() const { return (unsigned int)_s.size(); }
    bool isEmpty() const { return _s.empty(); }
    bool reserve(unsigned int size)
    {
        _s.reserve(size);
        return true;
    }

    bool concat(const String &text)
    {
        _s += text._s;
        return true;
    }
    bool concat(const char *text)
    {
        if (!text) return false;
        _s += text;
        return true;
    }
    bool concat(char c)
    {
        _s += c;
        return true;
    }
    String &operator+=(const String &text)
    {
        concat(text);
        return *this;
    }
    String &operator+=(const char *text)
    {
        concat(text);
        return *this;
    }
    String &operator+=(char c)
    {
        concat(c);
        return *this;
    }

    bool equals(const String &other) const { return _s == other._s; }
    bool equals(const char *other) const { return _s == (other ? other : ""); }
    bool operator==(const String &other) const { return equals(other); }
    bool operator==(const char *other) const { return equals(other); }
    bool operator!=(const String &other) const { return !equals(other); }
    bool operator!=(const char *other) const { return !equals(other); }
    bool operator<(const String &other) const { return _s < other._s; }

    char charAt(unsigned int index) const { return index < _s.size() ? _s[index] : 0; }
    bool startsWith(const String &prefix) const { return _s.compare(0, prefix._s.size(), prefix._s) == 0; }
    bool endsWith(const String &suffix) const
    {
        return _s.size() >= suffix._s.size() &&
               _s.compare(_s.size() - suffix._s.size(), suffix._s.size(), suffix._s) == 0;
    }
    int indexOf(char c, unsigned int from = 0) const;
    int indexOf(const String &text, unsigned int from = 0) const;
    // Arduino clamps both ends: substring(start, -1) runs to the end of the string.
    String substring(unsigned int left, unsigned int right) const;
    String substring(unsigned int left) const { return substring(left, length()); }
    void replace(char find, char with);
    void replace(const String &find, const String &with);
    void toUpperCase();
    void toLowerCase();
    void trim();
    long toInt() const { return strtol(_s.c_str(), nullptr, 10); }

private:
    std::string _s;
};

String operator+(const String &lhs, const String &rhs);
String operator+(const String &lhs, const char *rhs);
String operator+(const char *lhs, const String &rhs);
String operator+(const String &lhs, char rhs);
