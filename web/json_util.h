#pragma once

#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

namespace WebJson
{
    struct Value
    {
        enum class Type
        {
            Null,
            Bool,
            Int,
            Double,
            String,
            Array,
            Object
        };

        Type type = Type::Null;
        bool boolVal = false;
        std::int64_t intVal = 0;
        double doubleVal = 0.0;
        std::string strVal;
        std::vector<Value> arrVal;
        std::map<std::string, Value> objVal;

        [[nodiscard]] bool isNull() const { return type == Type::Null; }
        [[nodiscard]] bool isBool() const { return type == Type::Bool; }
        [[nodiscard]] bool isInt() const { return type == Type::Int; }
        [[nodiscard]] bool isNumber() const { return type == Type::Int || type == Type::Double; }
        [[nodiscard]] bool isString() const { return type == Type::String; }
        [[nodiscard]] bool isArray() const { return type == Type::Array; }
        [[nodiscard]] bool isObject() const { return type == Type::Object; }

        [[nodiscard]] const Value* find(const std::string& key) const
        {
            if (type != Type::Object)
            {
                return nullptr;
            }
            const auto it = objVal.find(key);
            return it == objVal.end() ? nullptr : &it->second;
        }
    };

    inline std::string escapeString(const std::string& input)
    {
        std::string out;
        out.reserve(input.size() + 8);
        for (const unsigned char ch : input)
        {
            switch (ch)
            {
            case '"':
                out += "\\\"";
                break;
            case '\\':
                out += "\\\\";
                break;
            case '\b':
                out += "\\b";
                break;
            case '\f':
                out += "\\f";
                break;
            case '\n':
                out += "\\n";
                break;
            case '\r':
                out += "\\r";
                break;
            case '\t':
                out += "\\t";
                break;
            default:
                if (ch < 0x20)
                {
                    char buf[7];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned int>(ch));
                    out += buf;
                }
                else
                {
                    out.push_back(static_cast<char>(ch));
                }
                break;
            }
        }
        return out;
    }

    inline std::string quote(const std::string& input)
    {
        return "\"" + escapeString(input) + "\"";
    }

    class Parser
    {
    public:
        explicit Parser(const std::string& src) : text(src) {}

        bool parse(Value& out, std::string& error)
        {
            skipWhitespace();
            if (!parseValue(out, 0, error))
            {
                return false;
            }
            skipWhitespace();
            if (pos != text.size())
            {
                error = "Unexpected trailing characters in JSON";
                return false;
            }
            return true;
        }

    private:
        static constexpr int maxDepth = 64;

        void skipWhitespace()
        {
            while (pos < text.size() && std::isspace(static_cast<unsigned char>(text[pos])))
            {
                ++pos;
            }
        }

        bool parseValue(Value& out, const int depth, std::string& error)
        {
            if (depth > maxDepth)
            {
                error = "JSON nesting depth exceeded";
                return false;
            }
            skipWhitespace();
            if (pos >= text.size())
            {
                error = "Unexpected end of JSON";
                return false;
            }

            const char c = text[pos];
            if (c == '{') return parseObject(out, depth + 1, error);
            if (c == '[') return parseArray(out, depth + 1, error);
            if (c == '"')
            {
                out.type = Value::Type::String;
                return parseString(out.strVal, error);
            }
            if (c == 't' && text.compare(pos, 4, "true") == 0)
            {
                pos += 4;
                out.type = Value::Type::Bool;
                out.boolVal = true;
                return true;
            }
            if (c == 'f' && text.compare(pos, 5, "false") == 0)
            {
                pos += 5;
                out.type = Value::Type::Bool;
                out.boolVal = false;
                return true;
            }
            if (c == 'n' && text.compare(pos, 4, "null") == 0)
            {
                pos += 4;
                out.type = Value::Type::Null;
                return true;
            }
            if (c == '-' || std::isdigit(static_cast<unsigned char>(c)))
            {
                return parseNumber(out, error);
            }

            error = "Invalid JSON token";
            return false;
        }

        bool parseObject(Value& out, const int depth, std::string& error)
        {
            ++pos; // '{'
            out.type = Value::Type::Object;
            out.objVal.clear();
            skipWhitespace();
            if (pos < text.size() && text[pos] == '}')
            {
                ++pos;
                return true;
            }

            while (pos < text.size())
            {
                skipWhitespace();
                if (pos >= text.size() || text[pos] != '"')
                {
                    error = "Expected string key in JSON object";
                    return false;
                }
                std::string key;
                if (!parseString(key, error))
                {
                    return false;
                }
                skipWhitespace();
                if (pos >= text.size() || text[pos] != ':')
                {
                    error = "Expected ':' after key in JSON object";
                    return false;
                }
                ++pos;
                Value val;
                if (!parseValue(val, depth, error))
                {
                    return false;
                }
                out.objVal[std::move(key)] = std::move(val);
                skipWhitespace();
                if (pos < text.size() && text[pos] == ',')
                {
                    ++pos;
                    continue;
                }
                if (pos < text.size() && text[pos] == '}')
                {
                    ++pos;
                    return true;
                }
                error = "Expected ',' or '}' in JSON object";
                return false;
            }

            error = "Unterminated JSON object";
            return false;
        }

        bool parseArray(Value& out, const int depth, std::string& error)
        {
            ++pos; // '['
            out.type = Value::Type::Array;
            out.arrVal.clear();
            skipWhitespace();
            if (pos < text.size() && text[pos] == ']')
            {
                ++pos;
                return true;
            }

            while (pos < text.size())
            {
                Value element;
                if (!parseValue(element, depth, error))
                {
                    return false;
                }
                out.arrVal.push_back(std::move(element));
                skipWhitespace();
                if (pos < text.size() && text[pos] == ',')
                {
                    ++pos;
                    continue;
                }
                if (pos < text.size() && text[pos] == ']')
                {
                    ++pos;
                    return true;
                }
                error = "Expected ',' or ']' in JSON array";
                return false;
            }

            error = "Unterminated JSON array";
            return false;
        }

        bool parseString(std::string& out, std::string& error)
        {
            ++pos; // '"'
            out.clear();
            while (pos < text.size())
            {
                const char c = text[pos++];
                if (c == '"')
                {
                    return true;
                }
                if (c == '\\')
                {
                    if (pos >= text.size())
                    {
                        error = "Invalid escape sequence in JSON string";
                        return false;
                    }
                    const char esc = text[pos++];
                    switch (esc)
                    {
                    case '"': out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/': out.push_back('/'); break;
                    case 'b': out.push_back('\b'); break;
                    case 'f': out.push_back('\f'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    case 'u':
                    {
                        if (pos + 4 > text.size())
                        {
                            error = "Invalid unicode escape in JSON string";
                            return false;
                        }
                        unsigned int codepoint = 0;
                        for (int i = 0; i < 4; ++i)
                        {
                            const char h = text[pos++];
                            codepoint <<= 4;
                            if (h >= '0' && h <= '9') codepoint |= static_cast<unsigned int>(h - '0');
                            else if (h >= 'a' && h <= 'f') codepoint |= static_cast<unsigned int>(h - 'a' + 10);
                            else if (h >= 'A' && h <= 'F') codepoint |= static_cast<unsigned int>(h - 'A' + 10);
                            else
                            {
                                error = "Invalid hex digit in unicode escape";
                                return false;
                            }
                        }
                        if (codepoint < 0x80)
                        {
                            out.push_back(static_cast<char>(codepoint));
                        }
                        else if (codepoint < 0x800)
                        {
                            out.push_back(static_cast<char>(0xC0 | (codepoint >> 6)));
                            out.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
                        }
                        else
                        {
                            out.push_back(static_cast<char>(0xE0 | (codepoint >> 12)));
                            out.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
                            out.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
                        }
                        break;
                    }
                    default:
                        error = "Unsupported escape sequence in JSON string";
                        return false;
                    }
                }
                else
                {
                    out.push_back(c);
                }
            }
            error = "Unterminated JSON string";
            return false;
        }

        bool parseNumber(Value& out, std::string& error)
        {
            const std::size_t start = pos;
            bool isFloat = false;
            if (text[pos] == '-') ++pos;
            if (pos >= text.size() || !std::isdigit(static_cast<unsigned char>(text[pos])))
            {
                error = "Invalid number in JSON";
                return false;
            }
            while (pos < text.size() && std::isdigit(static_cast<unsigned char>(text[pos]))) ++pos;
            if (pos < text.size() && text[pos] == '.')
            {
                isFloat = true;
                ++pos;
                if (pos >= text.size() || !std::isdigit(static_cast<unsigned char>(text[pos])))
                {
                    error = "Invalid fractional number in JSON";
                    return false;
                }
                while (pos < text.size() && std::isdigit(static_cast<unsigned char>(text[pos]))) ++pos;
            }
            if (pos < text.size() && (text[pos] == 'e' || text[pos] == 'E'))
            {
                isFloat = true;
                ++pos;
                if (pos < text.size() && (text[pos] == '+' || text[pos] == '-')) ++pos;
                if (pos >= text.size() || !std::isdigit(static_cast<unsigned char>(text[pos])))
                {
                    error = "Invalid exponent in JSON";
                    return false;
                }
                while (pos < text.size() && std::isdigit(static_cast<unsigned char>(text[pos]))) ++pos;
            }

            const std::string token = text.substr(start, pos - start);
            try
            {
                if (!isFloat)
                {
                    out.type = Value::Type::Int;
                    out.intVal = std::stoll(token);
                    out.doubleVal = static_cast<double>(out.intVal);
                }
                else
                {
                    out.type = Value::Type::Double;
                    out.doubleVal = std::stod(token);
                }
            }
            catch (...)
            {
                error = "Number out of range in JSON";
                return false;
            }
            return true;
        }

        const std::string& text;
        std::size_t pos = 0;
    };

    inline bool parse(const std::string& src, Value& out, std::string& error)
    {
        Parser parser(src);
        return parser.parse(out, error);
    }
} // namespace WebJson
