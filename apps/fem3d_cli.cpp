// fem3d-cli : exécutable autonome du moteur (docs/CLI.md). Un logiciel appelant (TSA) le lance dans son propre processus :
// une erreur du moteur, même un arrêt brutal, ne ferme jamais le logiciel appelant, et aucun des deux n'a besoin de
// l'autre pour être compilé.
//
//   fem3d-cli <modèle.json> <résultats.json>     modèle « tsa-fem3d-model/1 » → résultats « tsa-fem3d-results/1 »
//   fem3d-cli --version                          version du moteur et des formats
//
// Codes de sortie : 0 calcul fait ; 1 usage ; 2 modèle invalide ; 3 mécanisme (structure instable) ; 4 lecture ou
// écriture ; 5 erreur interne. En cas d'échec (2 à 5), le fichier de résultats contient l'erreur au format
// « tsa-fem3d-error/1 » ({ "format", "code", "message" }) quand il peut être écrit.

#include "Fem3D/Analysis/LinearStaticAnalysis.h"
#include "Fem3D/Core/Fem3DError.h"
#include "Fem3D/IO/ModelJsonReader.h"
#include "Fem3D/Results/ResultsJsonWriter.h"

#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace
{
using namespace TSA::Fem3D;

constexpr char kErrorFormat[] = "tsa-fem3d-error/1";

enum ExitCode { Ok = 0, Usage = 1, InvalidModel = 2, MechanismCode = 3, Io = 4, Internal = 5 };

const char* codeName(ErrorCode code)
{
    switch (code)
    {
    case ErrorCode::InvalidInput: return "InvalidInput";
    case ErrorCode::UnknownReference: return "UnknownReference";
    case ErrorCode::DuplicateId: return "DuplicateId";
    case ErrorCode::DegenerateGeometry: return "DegenerateGeometry";
    case ErrorCode::Mechanism: return "Mechanism";
    case ErrorCode::NoFreeDof: return "NoFreeDof";
    case ErrorCode::IoError: return "IoError";
    }
    return "Internal";
}

int exitCodeOf(ErrorCode code)
{
    switch (code)
    {
    case ErrorCode::Mechanism:
    case ErrorCode::NoFreeDof: return MechanismCode;
    case ErrorCode::IoError: return Io;
    default: return InvalidModel;
    }
}

std::string jsonString(const std::string& s)
{
    std::string out = "\"";
    for (char c : s)
    {
        if (c == '"' || c == '\\') { out += '\\'; out += c; }
        else if (c == '\n') out += "\\n";
        else if (static_cast<unsigned char>(c) < 0x20) out += ' ';
        else out += c;
    }
    return out + "\"";
}

std::string utf8(const std::filesystem::path& p)   // C++20 : u8string() rend un std::u8string
{
    const auto s = p.u8string();
    return std::string(s.begin(), s.end());
}

bool writeFile(const std::filesystem::path& path, const std::string& text)
{
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out << text;
    return static_cast<bool>(out.flush());
}

int fail(const std::filesystem::path& output, const char* code, const std::string& message, int exitCode)
{
    std::cerr << "fem3d-cli : " << code << " : " << message << "\n";
    if (!output.empty())
        writeFile(output, std::string("{\n  \"format\": \"") + kErrorFormat + "\",\n  \"engine\": \"" + kEngineVersion + "\",\n  \"code\": \"" + code +
                              "\",\n  \"message\": " + jsonString(message) + "\n}\n");
    return exitCode;
}

int run(const std::filesystem::path& input, const std::filesystem::path& output)
{
    try
    {
        std::ifstream file(input, std::ios::binary);
        if (!file) return fail(output, "IoError", "lecture impossible : " + utf8(input), Io);
        std::ostringstream text;
        text << file.rdbuf();
        const ModelInput in = modelFromJson(text.str());

        const LinearStaticAnalysis analysis(in.model, in.options);
        AnalysisResults results;
        if (in.loadCaseIds.empty()) results = analysis.runAll();
        else
            for (int id : in.loadCaseIds) results.loadCases.push_back(analysis.run(id));

        if (!writeFile(output, resultsToJson(in.project, in.model, results)))
            return fail({}, "IoError", "écriture impossible : " + utf8(output), Io);
        return Ok;
    }
    catch (const Fem3DError& error)
    {
        return fail(output, codeName(error.code()), error.what(), exitCodeOf(error.code()));
    }
    catch (const std::exception& error)
    {
        return fail(output, "Internal", error.what(), Internal);
    }
}

int usage()
{
    std::cerr << "Usage : fem3d-cli <modèle.json> <résultats.json>\n        fem3d-cli --version\n";
    return Usage;
}

int version()
{
    std::cout << kEngineVersion << "\nmodel: " << kModelFormat << "\nresults: " << kResultsFormat << "\nerror: " << kErrorFormat << "\n";
    return Ok;
}
} // namespace

#ifdef _WIN32
int wmain(int argc, wchar_t** argv)
{
    if (argc == 2 && std::wstring(argv[1]) == L"--version") return version();
    if (argc != 3) return usage();
    return run(std::filesystem::path(argv[1]), std::filesystem::path(argv[2]));
}
#else
int main(int argc, char** argv)
{
    if (argc == 2 && std::string(argv[1]) == "--version") return version();
    if (argc != 3) return usage();
    return run(std::filesystem::path(argv[1]), std::filesystem::path(argv[2]));
}
#endif
