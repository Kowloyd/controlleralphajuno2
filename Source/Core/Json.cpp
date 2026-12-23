#include "Json.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace aj::json
{

static void writeString (std::string& out, const std::string& s)
{
    out += '"';
    for (unsigned char c : s)
    {
        switch (c)
        {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) { char b[8]; std::snprintf (b, sizeof (b), "\\u%04x", c); out += b; }
                else out += (char) c;
        }
    }
    out += '"';
}

void Value::write (std::string& out, int indent, int level) const
{
    auto nl = [&] (int lvl)
    {
        if (indent <= 0) return;
        out += '\n';
        out.append ((size_t) (indent * lvl), ' ');
    };

    switch (kind)
    {
        case Kind::Null:   out += "null"; break;
        case Kind::Bool:   out += boolean ? "true" : "false"; break;
        case Kind::Number:
        {
            char b[32];
            if (std::floor (number) == number && std::fabs (number) < 1e15)
                std::snprintf (b, sizeof (b), "%lld", (long long) number);
            else
                std::snprintf (b, sizeof (b), "%.9g", number);
            out += b;
            break;
        }
        case Kind::String: writeString (out, str); break;
        case Kind::Array:
        {
            out += '[';
            for (size_t i = 0; i < items.size(); ++i)
            {
                if (i) out += ',';
                nl (level + 1);
                items[i].write (out, indent, level + 1);
            }
            if (! items.empty()) nl (level);
            out += ']';
            break;
        }
        case Kind::Object:
        {
            out += '{';
            bool first = true;
            for (auto& [k, v] : members)
            {
                if (! first) out += ',';
                first = false;
                nl (level + 1);
                writeString (out, k);
                out += indent > 0 ? ": " : ":";
                v.write (out, indent, level + 1);
            }
            if (! members.empty()) nl (level);
            out += '}';
            break;
        }
    }
}

std::string Value::dump (int indent) const
{
    std::string out;
    write (out, indent, 0);
    return out;
}

namespace
{
    struct Parser
    {
        const std::string& s;
        size_t p = 0;
        std::string err;

        void ws() { while (p < s.size() && (s[p] == ' ' || s[p] == '\n' || s[p] == '\r' || s[p] == '\t')) ++p; }
        bool fail (const char* m) { if (err.empty()) err = std::string (m) + " at " + std::to_string (p); return false; }

        bool parseString (std::string& out)
        {
            if (p >= s.size() || s[p] != '"') return fail ("expected string");
            ++p;
            while (p < s.size() && s[p] != '"')
            {
                char c = s[p++];
                if (c == '\\')
                {
                    if (p >= s.size()) return fail ("bad escape");
                    char e = s[p++];
                    switch (e)
                    {
                        case 'n': out += '\n'; break;
                        case 'r': out += '\r'; break;
                        case 't': out += '\t'; break;
                        case 'b': out += '\b'; break;
                        case 'f': out += '\f'; break;
                        case 'u':
                        {
                            if (p + 4 > s.size()) return fail ("bad unicode escape");
                            unsigned cp = (unsigned) std::strtoul (s.substr (p, 4).c_str(), nullptr, 16);
                            p += 4;
                            if (cp < 0x80) out += (char) cp;
                            else if (cp < 0x800) { out += (char) (0xC0 | (cp >> 6)); out += (char) (0x80 | (cp & 0x3f)); }
                            else { out += (char) (0xE0 | (cp >> 12)); out += (char) (0x80 | ((cp >> 6) & 0x3f)); out += (char) (0x80 | (cp & 0x3f)); }
                            break;
                        }
                        default: out += e;
                    }
                }
                else out += c;
            }
            if (p >= s.size()) return fail ("unterminated string");
            ++p;
            return true;
        }

        bool parseValue (Value& v)
        {
            ws();
            if (p >= s.size()) return fail ("unexpected end");
            char c = s[p];
            if (c == '{')
            {
                ++p; v = Value::object(); ws();
                if (p < s.size() && s[p] == '}') { ++p; return true; }
                for (;;)
                {
                    ws(); std::string key;
                    if (! parseString (key)) return false;
                    ws(); if (p >= s.size() || s[p] != ':') return fail ("expected ':'");
                    ++p;
                    Value child; if (! parseValue (child)) return false;
                    v[key] = std::move (child);
                    ws();
                    if (p < s.size() && s[p] == ',') { ++p; continue; }
                    if (p < s.size() && s[p] == '}') { ++p; return true; }
                    return fail ("expected ',' or '}'");
                }
            }
            if (c == '[')
            {
                ++p; v = Value::array(); ws();
                if (p < s.size() && s[p] == ']') { ++p; return true; }
                for (;;)
                {
                    Value child; if (! parseValue (child)) return false;
                    v.push (std::move (child));
                    ws();
                    if (p < s.size() && s[p] == ',') { ++p; continue; }
                    if (p < s.size() && s[p] == ']') { ++p; return true; }
                    return fail ("expected ',' or ']'");
                }
            }
            if (c == '"') { std::string str; if (! parseString (str)) return false; v = Value (str); return true; }
            if (s.compare (p, 4, "true") == 0)  { p += 4; v = Value (true); return true; }
            if (s.compare (p, 5, "false") == 0) { p += 5; v = Value (false); return true; }
            if (s.compare (p, 4, "null") == 0)  { p += 4; v = Value(); return true; }
            char* end = nullptr;
            double d = std::strtod (s.c_str() + p, &end);
            if (end == s.c_str() + p) return fail ("unexpected character");
            p = (size_t) (end - s.c_str());
            v = Value (d);
            return true;
        }
    };
}

Value Value::parse (const std::string& text, std::string* error)
{
    Parser ps { text, 0, {} };
    Value v;
    if (! ps.parseValue (v))
    {
        if (error) *error = ps.err;
        return {};
    }
    if (error) error->clear();
    return v;
}

} // namespace aj::json
