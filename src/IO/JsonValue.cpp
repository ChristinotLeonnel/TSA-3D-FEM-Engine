#include "Fem3D/IO/JsonValue.h"

#include "Fem3D/Core/Fem3DError.h"

#include <charconv>
#include <cmath>

namespace TSA::Fem3D
{

namespace
{
[[noreturn]] void typeError(const std::string& where, const char* expected)
{
    throw Fem3DError(ErrorCode::InvalidInput, where + " : " + expected + " attendu");
}

void appendUtf8(std::string& out, unsigned code)
{
    if (code < 0x80) out += static_cast<char>(code);
    else if (code < 0x800)
    {
        out += static_cast<char>(0xC0 | (code >> 6));
        out += static_cast<char>(0x80 | (code & 0x3F));
    }
    else if (code < 0x10000)
    {
        out += static_cast<char>(0xE0 | (code >> 12));
        out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (code & 0x3F));
    }
    else
    {
        out += static_cast<char>(0xF0 | (code >> 18));
        out += static_cast<char>(0x80 | ((code >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (code & 0x3F));
    }
}
} // namespace

class JsonParser
{
public:
    explicit JsonParser(const std::string& text)
        : m_text(text)
    {
    }

    JsonValue document()
    {
        if (m_text.size() >= 3 && m_text.compare(0, 3, "\xEF\xBB\xBF") == 0) m_pos = 3;   // BOM UTF-8 toléré
        JsonValue v = value(0);
        skipSpace();
        if (m_pos != m_text.size()) fail("contenu après la fin du document");
        return v;
    }

private:
    static constexpr int kMaxDepth = 64;

    [[noreturn]] void fail(const std::string& what) const
    {
        std::size_t line = 1, column = 1;
        for (std::size_t i = 0; i < m_pos && i < m_text.size(); ++i)
        {
            if (m_text[i] == '\n') { ++line; column = 1; }
            else ++column;
        }
        throw Fem3DError(ErrorCode::InvalidInput,
                         "JSON invalide, ligne " + std::to_string(line) + ", colonne " + std::to_string(column) + " : " + what);
    }

    void skipSpace()
    {
        while (m_pos < m_text.size() && (m_text[m_pos] == ' ' || m_text[m_pos] == '\t' || m_text[m_pos] == '\n' || m_text[m_pos] == '\r'))
            ++m_pos;
    }

    bool consume(const char* word)
    {
        const std::size_t n = std::char_traits<char>::length(word);
        if (m_text.compare(m_pos, n, word) == 0)
        {
            m_pos += n;
            return true;
        }
        return false;
    }

    JsonValue value(int depth)
    {
        if (depth > kMaxDepth) fail("imbrication trop profonde");
        skipSpace();
        if (m_pos >= m_text.size()) fail("valeur attendue");
        JsonValue v;
        const char c = m_text[m_pos];
        if (c == '{') return object(depth);
        if (c == '[') return array(depth);
        if (c == '"')
        {
            v.m_kind = JsonValue::Kind::String;
            v.m_string = string();
            return v;
        }
        if (consume("true")) { v.m_kind = JsonValue::Kind::Boolean; v.m_bool = true; return v; }
        if (consume("false")) { v.m_kind = JsonValue::Kind::Boolean; v.m_bool = false; return v; }
        if (consume("null")) return v;
        if (c == '-' || (c >= '0' && c <= '9')) return number();
        fail(std::string("caractère inattendu « ") + c + " »");
    }

    JsonValue number()
    {
        const std::size_t start = m_pos;
        if (m_text[m_pos] == '-') ++m_pos;
        auto digits = [&] {
            const std::size_t s = m_pos;
            while (m_pos < m_text.size() && m_text[m_pos] >= '0' && m_text[m_pos] <= '9') ++m_pos;
            return m_pos > s;
        };
        if (!digits()) fail("nombre invalide");
        if (m_pos < m_text.size() && m_text[m_pos] == '.')
        {
            ++m_pos;
            if (!digits()) fail("nombre invalide");
        }
        if (m_pos < m_text.size() && (m_text[m_pos] == 'e' || m_text[m_pos] == 'E'))
        {
            ++m_pos;
            if (m_pos < m_text.size() && (m_text[m_pos] == '+' || m_text[m_pos] == '-')) ++m_pos;
            if (!digits()) fail("exposant invalide");
        }
        JsonValue v;
        v.m_kind = JsonValue::Kind::Number;
        const auto result = std::from_chars(m_text.data() + start, m_text.data() + m_pos, v.m_number);
        if (result.ec != std::errc() || !std::isfinite(v.m_number)) fail("nombre hors limites");
        return v;
    }

    unsigned hex4()
    {
        if (m_pos + 4 > m_text.size()) fail("échappement \\u incomplet");
        unsigned code = 0;
        for (int k = 0; k < 4; ++k)
        {
            const char h = m_text[m_pos++];
            code <<= 4;
            if (h >= '0' && h <= '9') code |= static_cast<unsigned>(h - '0');
            else if (h >= 'a' && h <= 'f') code |= static_cast<unsigned>(h - 'a' + 10);
            else if (h >= 'A' && h <= 'F') code |= static_cast<unsigned>(h - 'A' + 10);
            else fail("échappement \\u invalide");
        }
        return code;
    }

    std::string string()
    {
        ++m_pos;   // "
        std::string out;
        while (true)
        {
            if (m_pos >= m_text.size()) fail("chaîne non terminée");
            const char c = m_text[m_pos++];
            if (c == '"') return out;
            if (static_cast<unsigned char>(c) < 0x20) fail("caractère de contrôle dans une chaîne");
            if (c != '\\')
            {
                out += c;
                continue;
            }
            if (m_pos >= m_text.size()) fail("échappement incomplet");
            const char e = m_text[m_pos++];
            switch (e)
            {
            case '"': out += '"'; break;
            case '\\': out += '\\'; break;
            case '/': out += '/'; break;
            case 'b': out += '\b'; break;
            case 'f': out += '\f'; break;
            case 'n': out += '\n'; break;
            case 'r': out += '\r'; break;
            case 't': out += '\t'; break;
            case 'u':
            {
                unsigned code = hex4();
                if (code >= 0xD800 && code <= 0xDBFF)   // paire de substitution
                {
                    if (!consume("\\u")) fail("paire de substitution incomplète");
                    const unsigned low = hex4();
                    if (low < 0xDC00 || low > 0xDFFF) fail("paire de substitution invalide");
                    code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
                }
                appendUtf8(out, code);
                break;
            }
            default: fail("échappement inconnu");
            }
        }
    }

    JsonValue array(int depth)
    {
        ++m_pos;   // [
        JsonValue v;
        v.m_kind = JsonValue::Kind::Array;
        skipSpace();
        if (m_pos < m_text.size() && m_text[m_pos] == ']') { ++m_pos; return v; }
        while (true)
        {
            v.m_array.push_back(value(depth + 1));
            skipSpace();
            if (m_pos < m_text.size() && m_text[m_pos] == ',') { ++m_pos; continue; }
            if (m_pos < m_text.size() && m_text[m_pos] == ']') { ++m_pos; return v; }
            fail("« , » ou « ] » attendu");
        }
    }

    JsonValue object(int depth)
    {
        ++m_pos;   // {
        JsonValue v;
        v.m_kind = JsonValue::Kind::Object;
        v.m_object = std::make_shared<std::map<std::string, JsonValue>>();
        skipSpace();
        if (m_pos < m_text.size() && m_text[m_pos] == '}') { ++m_pos; return v; }
        while (true)
        {
            skipSpace();
            if (m_pos >= m_text.size() || m_text[m_pos] != '"') fail("nom de membre attendu");
            std::string key = string();
            skipSpace();
            if (m_pos >= m_text.size() || m_text[m_pos] != ':') fail("« : » attendu");
            ++m_pos;
            if (v.m_object->count(key)) fail("membre « " + key + " » en double");
            (*v.m_object)[key] = value(depth + 1);
            skipSpace();
            if (m_pos < m_text.size() && m_text[m_pos] == ',') { ++m_pos; continue; }
            if (m_pos < m_text.size() && m_text[m_pos] == '}') { ++m_pos; return v; }
            fail("« , » ou « } » attendu");
        }
    }

    const std::string& m_text;
    std::size_t m_pos = 0;
};

JsonValue JsonValue::parse(const std::string& text) { return JsonParser(text).document(); }

double JsonValue::number(const std::string& where) const
{
    if (m_kind != Kind::Number) typeError(where, "nombre");
    return m_number;
}

int JsonValue::integer(const std::string& where) const
{
    if (m_kind != Kind::Number || m_number != std::floor(m_number) || std::abs(m_number) > 2147483647.0)
        typeError(where, "entier");
    return static_cast<int>(m_number);
}

bool JsonValue::boolean(const std::string& where) const
{
    if (m_kind != Kind::Boolean) typeError(where, "booléen");
    return m_bool;
}

const std::string& JsonValue::string(const std::string& where) const
{
    if (m_kind != Kind::String) typeError(where, "chaîne");
    return m_string;
}

const std::vector<JsonValue>& JsonValue::array(const std::string& where) const
{
    if (m_kind != Kind::Array) typeError(where, "tableau");
    return m_array;
}

bool JsonValue::has(const std::string& key) const { return m_kind == Kind::Object && m_object->count(key) > 0; }

const JsonValue& JsonValue::at(const std::string& key, const std::string& where) const
{
    if (m_kind != Kind::Object) typeError(where, "objet");
    const auto it = m_object->find(key);
    if (it == m_object->end()) throw Fem3DError(ErrorCode::InvalidInput, where + " : membre « " + key + " » manquant");
    return it->second;
}

const JsonValue* JsonValue::find(const std::string& key) const
{
    if (m_kind != Kind::Object) return nullptr;
    const auto it = m_object->find(key);
    return it == m_object->end() || it->second.isNull() ? nullptr : &it->second;
}

} // namespace TSA::Fem3D
