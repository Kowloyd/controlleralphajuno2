// Small dependency-free JSON value, writer and parser used by the preset and
// pattern formats, so that the core library builds and is tested without JUCE.
#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace aj::json
{

class Value
{
public:
    enum class Kind { Null, Bool, Number, String, Array, Object };

    Value() = default;
    Value (bool b)               : kind (Kind::Bool), boolean (b) {}
    Value (int n)                : kind (Kind::Number), number (n) {}
    Value (double n)             : kind (Kind::Number), number (n) {}
    Value (const char* s)        : kind (Kind::String), str (s) {}
    Value (std::string s)        : kind (Kind::String), str (std::move (s)) {}

    static Value array()         { Value v; v.kind = Kind::Array; return v; }
    static Value object()        { Value v; v.kind = Kind::Object; return v; }

    Kind getKind() const         { return kind; }
    bool isNull() const          { return kind == Kind::Null; }
    bool isArray() const         { return kind == Kind::Array; }
    bool isObject() const        { return kind == Kind::Object; }

    bool        asBool (bool def = false) const           { return kind == Kind::Bool ? boolean : def; }
    double      asNumber (double def = 0) const           { return kind == Kind::Number ? number : def; }
    int         asInt (int def = 0) const                 { return kind == Kind::Number ? (int) number : def; }
    std::string asString (const std::string& def = {}) const { return kind == Kind::String ? str : def; }

    // array
    void push (Value v)                         { kind = Kind::Array; items.push_back (std::move (v)); }
    size_t size() const                         { return kind == Kind::Array ? items.size() : members.size(); }
    const Value& operator[] (size_t i) const    { static Value nullV; return i < items.size() ? items[i] : nullV; }

    // object
    Value& operator[] (const std::string& k)    { kind = Kind::Object; return members[k]; }
    const Value& get (const std::string& k) const
    {
        static Value nullV;
        auto it = members.find (k);
        return it == members.end() ? nullV : it->second;
    }
    bool has (const std::string& k) const       { return members.count (k) > 0; }
    const std::map<std::string, Value>& getMembers() const { return members; }

    std::string dump (int indent = 2) const;
    static Value parse (const std::string& text, std::string* error = nullptr);

private:
    void write (std::string& out, int indent, int level) const;

    Kind kind = Kind::Null;
    bool boolean = false;
    double number = 0;
    std::string str;
    std::vector<Value> items;
    std::map<std::string, Value> members;
};

} // namespace aj::json
