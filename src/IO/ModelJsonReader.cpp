#include "Fem3D/IO/ModelJsonReader.h"

#include "Fem3D/Core/Fem3DError.h"
#include "Fem3D/IO/JsonValue.h"

#include <fstream>
#include <sstream>

namespace TSA::Fem3D
{

namespace
{
std::string at(const std::string& list, std::size_t index) { return list + "[" + std::to_string(index) + "]"; }

Vector3 vector3(const JsonValue& v, const std::string& where)
{
    const auto& a = v.array(where);
    if (a.size() != 3) throw Fem3DError(ErrorCode::InvalidInput, where + " : 3 nombres attendus");
    return Vector3(a[0].number(where), a[1].number(where), a[2].number(where));
}

template <std::size_t N, typename T, typename F>
std::array<T, N> fixedArray(const JsonValue& v, const std::string& where, F read)
{
    const auto& a = v.array(where);
    if (a.size() != N) throw Fem3DError(ErrorCode::InvalidInput, where + " : " + std::to_string(N) + " valeurs attendues");
    std::array<T, N> out{};
    for (std::size_t k = 0; k < N; ++k) out[k] = read(a[k], where);
    return out;
}

const std::vector<JsonValue>& optionalList(const JsonValue& root, const char* key, const std::string& where)
{
    static const std::vector<JsonValue> empty;
    const JsonValue* v = root.find(key);
    return v ? v->array(where + "." + key) : empty;
}

std::optional<double> optionalNumber(const JsonValue& o, const char* key, const std::string& where)
{
    const JsonValue* v = o.find(key);
    return v ? std::optional<double>(v->number(where + "." + key)) : std::nullopt;
}

LoadFrame frame(const JsonValue& o, const std::string& where)
{
    const JsonValue* v = o.find("frame");
    if (!v) return LoadFrame::Local;
    const std::string& f = v->string(where + ".frame");
    if (f == "local") return LoadFrame::Local;
    if (f == "global") return LoadFrame::Global;
    throw Fem3DError(ErrorCode::InvalidInput, where + ".frame : « local » ou « global » attendu");
}

template <typename Load>
Load distributed(const JsonValue& o, const std::string& where)
{
    Load l;
    l.elementId = o.at("element", where).integer(where + ".element");
    l.frame = frame(o, where);
    l.startIntensity = vector3(o.at("start", where), where + ".start");
    const JsonValue* end = o.find("end");
    l.endIntensity = end ? vector3(*end, where + ".end") : l.startIntensity;
    l.startPosition = optionalNumber(o, "a", where).value_or(0.0);
    l.endPosition = optionalNumber(o, "b", where);
    return l;
}
} // namespace

ModelInput modelFromJson(const std::string& json)
{
    const JsonValue root = JsonValue::parse(json);
    const std::string format = root.at("format", "document").string("format");
    if (format != kModelFormat)
        throw Fem3DError(ErrorCode::InvalidInput, "format « " + format + " » non pris en charge (attendu : " + kModelFormat + ")");

    ModelInput in;
    if (const JsonValue* p = root.find("project")) in.project = p->string("project");
    if (const JsonValue* units = root.find("units"))
    {
        // Le moteur est sans unité : il exige seulement un système cohérent, déclaré ici pour le fichier de résultats.
        if (const JsonValue* f = units->find("force"); f && f->string("units.force") != "kN")
            throw Fem3DError(ErrorCode::InvalidInput, "units.force : seul « kN » est pris en charge (avec units.length « m »)");
        if (const JsonValue* l = units->find("length"); l && l->string("units.length") != "m")
            throw Fem3DError(ErrorCode::InvalidInput, "units.length : seul « m » est pris en charge (avec units.force « kN »)");
    }
    if (const JsonValue* options = root.find("options"))
        if (const JsonValue* s = options->find("stationsPerElement"))
            in.options.stationsPerElement = s->integer("options.stationsPerElement");
    if (in.options.stationsPerElement < 2)
        throw Fem3DError(ErrorCode::InvalidInput, "options.stationsPerElement : au moins 2 (les deux extrémités)");

    StructuralModel3D& m = in.model;
    const auto& materials = optionalList(root, "materials", "document");
    for (std::size_t i = 0; i < materials.size(); ++i)
    {
        const std::string w = at("materials", i);
        m.addMaterial({ materials[i].at("name", w).string(w + ".name"), materials[i].at("E", w).number(w + ".E"),
                        materials[i].at("G", w).number(w + ".G") });
    }
    const auto& sections = optionalList(root, "sections", "document");
    for (std::size_t i = 0; i < sections.size(); ++i)
    {
        const std::string w = at("sections", i);
        const JsonValue& o = sections[i];
        BeamSection3D s;
        s.name = o.at("name", w).string(w + ".name");
        s.area = o.at("A", w).number(w + ".A");
        s.inertiaY = o.at("Iy", w).number(w + ".Iy");
        s.inertiaZ = o.at("Iz", w).number(w + ".Iz");
        s.torsionConstant = o.at("J", w).number(w + ".J");
        s.shearAreaY = optionalNumber(o, "Asy", w);
        s.shearAreaZ = optionalNumber(o, "Asz", w);
        s.yExtreme = optionalNumber(o, "yExtreme", w);
        s.zExtreme = optionalNumber(o, "zExtreme", w);
        s.torsionModulus = optionalNumber(o, "Wt", w);
        m.addSection(s);
    }
    const auto& nodes = optionalList(root, "nodes", "document");
    for (std::size_t i = 0; i < nodes.size(); ++i)
    {
        const std::string w = at("nodes", i);
        m.addNode(nodes[i].at("id", w).integer(w + ".id"), vector3(nodes[i].at("xyz", w), w + ".xyz"));
    }
    const auto& elements = optionalList(root, "elements", "document");
    for (std::size_t i = 0; i < elements.size(); ++i)
    {
        const std::string w = at("elements", i);
        const JsonValue& o = elements[i];
        ElementDefinition d;
        d.id = o.at("id", w).integer(w + ".id");
        const auto ends = fixedArray<2, int>(o.at("nodes", w), w + ".nodes", [](const JsonValue& v, const std::string& s) { return v.integer(s); });
        d.startNodeId = ends[0];
        d.endNodeId = ends[1];
        d.material = o.at("material", w).string(w + ".material");
        d.section = o.at("section", w).string(w + ".section");
        if (const JsonValue* f = o.find("formulation"))
        {
            const std::string& name = f->string(w + ".formulation");
            if (name == "Euler-Bernoulli") d.formulation = BeamFormulation::EulerBernoulli;
            else if (name == "Timoshenko") d.formulation = BeamFormulation::Timoshenko;
            else throw Fem3DError(ErrorCode::InvalidInput, w + ".formulation : « Euler-Bernoulli » ou « Timoshenko » attendu");
        }
        if (const JsonValue* v = o.find("vectorXZ")) d.vectorXZ = vector3(*v, w + ".vectorXZ");
        if (const JsonValue* r = o.find("releases"))
        {
            const auto b = fixedArray<4, bool>(*r, w + ".releases", [](const JsonValue& v, const std::string& s) { return v.boolean(s); });
            d.releases = { b[0], b[1], b[2], b[3] };
        }
        m.addElement(d);
    }
    const auto& supports = optionalList(root, "supports", "document");
    for (std::size_t i = 0; i < supports.size(); ++i)
    {
        const std::string w = at("supports", i);
        NodeRestraint r;
        r.nodeId = supports[i].at("node", w).integer(w + ".node");
        r.fixed = fixedArray<kDofsPerNode, bool>(supports[i].at("fixed", w), w + ".fixed",
                                                 [](const JsonValue& v, const std::string& s) { return v.boolean(s); });
        if (const JsonValue* p = supports[i].find("prescribed"))
            r.prescribed = fixedArray<kDofsPerNode, double>(*p, w + ".prescribed", [](const JsonValue& v, const std::string& s) { return v.number(s); });
        m.setRestraint(r);
    }
    const auto& springs = optionalList(root, "springs", "document");
    for (std::size_t i = 0; i < springs.size(); ++i)
    {
        const std::string w = at("springs", i);
        NodalSpring s;
        s.nodeId = springs[i].at("node", w).integer(w + ".node");
        s.stiffness = fixedArray<kDofsPerNode, double>(springs[i].at("stiffness", w), w + ".stiffness",
                                                       [](const JsonValue& v, const std::string& t) { return v.number(t); });
        m.setSpring(s);
    }
    const auto& cases = optionalList(root, "loadCases", "document");
    for (std::size_t i = 0; i < cases.size(); ++i)
    {
        const std::string w = at("loadCases", i);
        const JsonValue& o = cases[i];
        LoadCase3D lc;
        lc.id = o.at("id", w).integer(w + ".id");
        if (const JsonValue* n = o.find("name")) lc.name = n->string(w + ".name");
        const auto& nodal = optionalList(o, "nodalLoads", w);
        for (std::size_t k = 0; k < nodal.size(); ++k)
        {
            const std::string wk = at(w + ".nodalLoads", k);
            NodalLoad3D l;
            l.nodeId = nodal[k].at("node", wk).integer(wk + ".node");
            if (const JsonValue* f = nodal[k].find("force")) l.force = vector3(*f, wk + ".force");
            if (const JsonValue* mo = nodal[k].find("moment")) l.moment = vector3(*mo, wk + ".moment");
            lc.nodalLoads.push_back(l);
        }
        const auto& dist = optionalList(o, "distributedLoads", w);
        for (std::size_t k = 0; k < dist.size(); ++k) lc.distributedLoads.push_back(distributed<DistributedLoad3D>(dist[k], at(w + ".distributedLoads", k)));
        const auto& points = optionalList(o, "pointLoads", w);
        for (std::size_t k = 0; k < points.size(); ++k)
        {
            const std::string wk = at(w + ".pointLoads", k);
            PointLoad3D l;
            l.elementId = points[k].at("element", wk).integer(wk + ".element");
            l.frame = frame(points[k], wk);
            l.position = points[k].at("position", wk).number(wk + ".position");
            l.force = vector3(points[k].at("force", wk), wk + ".force");
            lc.pointLoads.push_back(l);
        }
        const auto& moments = optionalList(o, "distributedMoments", w);
        for (std::size_t k = 0; k < moments.size(); ++k)
            lc.distributedMoments.push_back(distributed<DistributedMoment3D>(moments[k], at(w + ".distributedMoments", k)));
        m.addLoadCase(lc);
    }
    if (const JsonValue* analysis = root.find("analysis"))
        if (const JsonValue* ids = analysis->find("loadCases"))
        {
            const auto& list = ids->array("analysis.loadCases");
            for (std::size_t k = 0; k < list.size(); ++k)
            {
                const int id = list[k].integer(at("analysis.loadCases", k));
                m.loadCase(id);   // lève UnknownReference si le cas n'existe pas
                in.loadCaseIds.push_back(id);
            }
        }
    m.validate();
    return in;
}

ModelInput readModelJson(const std::string& path)
{
    std::ifstream file(path, std::ios::binary);
    if (!file) throw Fem3DError(ErrorCode::IoError, "lecture impossible : " + path);
    std::ostringstream text;
    text << file.rdbuf();
    return modelFromJson(text.str());
}

} // namespace TSA::Fem3D
