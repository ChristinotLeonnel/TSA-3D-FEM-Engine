#pragma once

// Format d'entrée « tsa-fem3d-model/1 » (docs/MODEL_FORMAT.md) : modèle, cas de charge et options de calcul lus par
// l'exécutable fem3d-cli. C'est, avec « tsa-fem3d-results/1 », l'unique interface entre le moteur et un logiciel
// appelant (TSA) : aucun en-tête C++ du moteur n'est partagé.

#include "Fem3D/Analysis/LinearStaticAnalysis.h"
#include "Fem3D/Model/StructuralModel3D.h"

#include <string>
#include <vector>

namespace TSA::Fem3D
{

inline constexpr char kModelFormat[] = "tsa-fem3d-model/1";

struct ModelInput
{
    std::string project;
    StructuralModel3D model;
    AnalysisOptions options;
    std::vector<int> loadCaseIds;   ///< cas à calculer ; vide : tous
};

/// @throws Fem3DError (InvalidInput, UnknownReference, DuplicateId, DegenerateGeometry, IoError)
ModelInput readModelJson(const std::string& path);
ModelInput modelFromJson(const std::string& json);

} // namespace TSA::Fem3D
