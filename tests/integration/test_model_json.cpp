// Format d'entrée « tsa-fem3d-model/1 » (docs/MODEL_FORMAT.md) : lecture JSON, modèle identique à celui construit en
// code, erreurs refusées avec leur emplacement. Interface de l'exécutable fem3d-cli.

#include "TestFramework.h"
#include "TestModels.h"

#include "Fem3D/IO/JsonValue.h"
#include "Fem3D/IO/ModelJsonReader.h"
#include "Fem3D/Results/ResultsJsonWriter.h"

using namespace Fem3DTest;

namespace
{
constexpr double kExact = 1e-12;

/// Console de 4 m (acier, rectangle 0,3 × 0,5), charge en bout, charge répartie partielle, rotule absente ;
/// mêmes données que consoleInCode().
const char* const kConsole = R"({
  "format": "tsa-fem3d-model/1",
  "project": "Console éprouvée",
  "units": { "force": "kN", "length": "m" },
  "options": { "stationsPerElement": 5 },
  "materials": [ { "name": "S", "E": 210e6, "G": 81e6 } ],
  "sections": [ { "name": "R", "A": 0.15, "Iy": 0.003125, "Iz": 0.001125, "J": 0.0028125 } ],
  "nodes": [ { "id": 1, "xyz": [0, 0, 0] }, { "id": 2, "xyz": [4, 0, 0] } ],
  "elements": [ { "id": 7, "nodes": [1, 2], "material": "S", "section": "R", "formulation": "Euler-Bernoulli",
                  "vectorXZ": [0, 0, 1] } ],
  "supports": [ { "node": 1, "fixed": [true, true, true, true, true, true] } ],
  "loadCases": [
    { "id": 1, "name": "Bout", "nodalLoads": [ { "node": 2, "force": [0, 0, -10] } ] },
    { "id": 2, "name": "Répartie", "distributedLoads": [ { "element": 7, "frame": "global", "start": [0, 0, -5], "a": 1, "b": 3 } ] }
  ],
  "analysis": { "loadCases": [2, 1] }
})";

StructuralModel3D consoleInCode()
{
    StructuralModel3D m;
    m.addMaterial(steel());
    BeamSection3D s;
    s.name = "R";
    s.area = 0.15;
    s.inertiaY = 0.003125;
    s.inertiaZ = 0.001125;
    s.torsionConstant = 0.0028125;
    m.addSection(s);
    m.addNode(1, Vector3::Zero());
    m.addNode(2, Vector3(4, 0, 0));
    m.addElement({ 7, 1, 2, "S", "R", BeamFormulation::EulerBernoulli, Vector3(0, 0, 1) });
    m.setRestraint(NodeRestraint::fullyFixed(1));
    m.addLoadCase({ 1, "Bout", { { 2, Vector3(0, 0, -10), Vector3::Zero() } }, {}, {}, {} });
    m.addLoadCase({ 2, "Répartie", {}, { { 7, LoadFrame::Global, Vector3(0, 0, -5), Vector3(0, 0, -5), 1.0, 3.0 } }, {}, {} });
    return m;
}

std::string errorOf(const std::string& json)
{
    try
    {
        modelFromJson(json);
    }
    catch (const Fem3DError& error)
    {
        return error.what();
    }
    return {};
}

std::string console(const std::string& from, const std::string& to)
{
    std::string text = kConsole;
    const auto at = text.find(from);
    if (at == std::string::npos) throw std::runtime_error("motif absent du modèle de test : " + from);
    return text.replace(at, from.size(), to);
}
} // namespace

FEM3D_TEST(json_reader_values_escapes_and_errors)
{
    const JsonValue v = JsonValue::parse(R"( { "a": [1, -2.5e-3, true, null], "s": "é\n\"x\"", "o": {} } )");
    const auto& a = v.at("a", "doc").array("a");
    CHECK(a.size() == 4 && a[0].integer("a0") == 1 && a[2].boolean("a2") && a[3].isNull(), "tableau lu");
    CHECK_NEAR(a[1].number("a1"), -2.5e-3, kExact, "nombre en notation scientifique");
    CHECK(v.at("s", "doc").string("s") == "\xC3\xA9\n\"x\"", "échappements et UTF-8");
    CHECK(v.find("absent") == nullptr && v.find("o") != nullptr, "membre facultatif");
    const auto refused = [](const char* text) {
        try { JsonValue::parse(text); } catch (const Fem3DError& e) { return std::string(e.what()); }
        return std::string();
    };
    CHECK(refused("{\n  \"a\": 1,\n  \"a\": 2\n}").find("ligne 3") != std::string::npos, "membre en double, ligne indiquée");
    CHECK(!refused("[1, 2,]").empty() && !refused("{\"a\" 1}").empty() && !refused("01x").empty() && !refused("[1] 2").empty(),
          "syntaxes invalides refusées");
}

FEM3D_TEST(model_json_gives_the_same_results_as_the_model_built_in_code)
{
    const ModelInput in = modelFromJson(kConsole);
    CHECK(in.project == "Console \xC3\xA9prouv\xC3\xA9" + std::string("e") && in.options.stationsPerElement == 5, "projet et options");
    CHECK((in.loadCaseIds == std::vector<int>{ 2, 1 }), "cas demandés, dans l'ordre");

    const StructuralModel3D reference = consoleInCode();
    AnalysisOptions options;
    options.stationsPerElement = 5;
    for (int id : { 1, 2 })
    {
        const LoadCaseResults fromJson = LinearStaticAnalysis(in.model, in.options).run(id);
        const LoadCaseResults fromCode = LinearStaticAnalysis(reference, options).run(id);
        for (Dof d : { Dof::Ux, Dof::Uy, Dof::Uz, Dof::Rx, Dof::Ry, Dof::Rz })
            CHECK_NEAR(tipValue(fromJson, 2, d), tipValue(fromCode, 2, d), kExact, "déplacement du bout, cas " << id);
        for (int k = 0; k < 12; ++k)
            CHECK_NEAR(fromJson.elements[0].endForcesLocal(k), fromCode.elements[0].endForcesLocal(k), kExact, "effort d'extrémité " << k);
        CHECK(fromJson.elements[0].stations.size() == 5, "stations demandées");
    }
    // Contrôle analytique : flèche P L³ / (3 E I) de la console chargée en bout (Iy : flexion dans le plan xz).
    const double expected = -10.0 * 64.0 / (3.0 * kE * 0.003125);
    CHECK_NEAR(tipValue(LinearStaticAnalysis(in.model, in.options).run(1), 2, Dof::Uz), expected, 1e-9, "P L³ / 3EI");
    // Les résultats se réécrivent au format de sortie (chemin de fem3d-cli)
    AnalysisResults all;
    for (int id : in.loadCaseIds) all.loadCases.push_back(LinearStaticAnalysis(in.model, in.options).run(id));
    const std::string out = resultsToJson(in.project, in.model, all);
    CHECK(out.find("\"tsa-fem3d-results/1\"") != std::string::npos && out.find("\"Bout\"") != std::string::npos, "résultats écrits");
}

FEM3D_TEST(model_json_errors_name_their_location)
{
    CHECK(errorOf(console("tsa-fem3d-model/1", "tsa-fem3d-model/9")).find("non pris en charge") != std::string::npos, "version refusée");
    CHECK(errorOf(console("\"G\": 81e6", "\"Gx\": 81e6")).find("materials[0] : membre « G » manquant") != std::string::npos, "membre manquant situé");
    CHECK(errorOf(console("\"nodes\": [1, 2]", "\"nodes\": [1, 9]")).find("9") != std::string::npos, "nœud inconnu");
    CHECK(errorOf(console("\"force\": \"kN\"", "\"force\": \"N\"")).find("units.force") != std::string::npos, "unités refusées");
    CHECK(errorOf(console("\"frame\": \"global\"", "\"frame\": \"monde\"")).find("loadCases[1].distributedLoads[0].frame") != std::string::npos,
          "repère de charge inconnu situé");
    CHECK(errorOf(console("\"loadCases\": [2, 1]", "\"loadCases\": [3]")).find("3") != std::string::npos, "cas demandé inexistant");
    CHECK(errorOf(console("[true, true, true, true, true, true]", "[true, true, true]")).find("6 valeurs attendues") != std::string::npos,
          "taille de tableau contrôlée");
    CHECK(errorOf(console("\"stationsPerElement\": 5", "\"stationsPerElement\": 1")).find("stationsPerElement") != std::string::npos,
          "stations insuffisantes");
}
