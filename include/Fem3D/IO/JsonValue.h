#pragma once

// Lecture JSON minimale (RFC 8259) pour le format d'entrée « tsa-fem3d-model/1 » : le moteur ne dépend d'aucune
// bibliothèque JSON (même principe que ResultsJsonWriter). Arbre de valeurs immuable ; toute erreur de syntaxe lève
// Fem3DError(InvalidInput) avec la ligne et la colonne.

#include <cstddef>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace TSA::Fem3D
{

class JsonValue
{
public:
    enum class Kind { Null, Boolean, Number, String, Array, Object };

    JsonValue() = default;
    static JsonValue parse(const std::string& text);

    Kind kind() const { return m_kind; }
    bool isNull() const { return m_kind == Kind::Null; }
    bool isNumber() const { return m_kind == Kind::Number; }
    bool isString() const { return m_kind == Kind::String; }
    bool isArray() const { return m_kind == Kind::Array; }
    bool isObject() const { return m_kind == Kind::Object; }
    bool isBoolean() const { return m_kind == Kind::Boolean; }

    /// Accès typés : lèvent Fem3DError(InvalidInput) en nommant `where` si le type ne convient pas.
    double number(const std::string& where) const;
    int integer(const std::string& where) const;
    bool boolean(const std::string& where) const;
    const std::string& string(const std::string& where) const;
    const std::vector<JsonValue>& array(const std::string& where) const;

    /// Objet : membre présent ?
    bool has(const std::string& key) const;
    /// Membre obligatoire (lève si absent) ; `where` situe l'objet dans le fichier.
    const JsonValue& at(const std::string& key, const std::string& where) const;
    /// Membre facultatif : nullptr si absent ou null.
    const JsonValue* find(const std::string& key) const;

private:
    friend class JsonParser;
    Kind m_kind = Kind::Null;
    bool m_bool = false;
    double m_number = 0.0;
    std::string m_string;
    std::vector<JsonValue> m_array;
    std::shared_ptr<std::map<std::string, JsonValue>> m_object;
};

} // namespace TSA::Fem3D
